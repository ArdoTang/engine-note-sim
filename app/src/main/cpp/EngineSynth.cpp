#include "EngineSynth.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;
constexpr float kIdleRpm = 900.0f;
constexpr float kGearRatios[6] = {3.45f, 2.05f, 1.38f, 1.00f, 0.78f, 0.64f};
constexpr float kFinalDrive = 3.9f;
constexpr float kWheelRadius = 0.31f;
constexpr float kVehicleMass = 1320.0f;
constexpr float kDrivetrainEff = 0.9f;

inline float clampf(float v, float lo, float hi) noexcept {
    return v < lo ? lo : (v > hi ? hi : v);
}

inline int clampi(int v, int lo, int hi) noexcept {
    return v < lo ? lo : (v > hi ? hi : v);
}
}  // namespace

EngineSynth::EngineSynth() noexcept {
    for (int i = 0; i < kMaxIgnitionAngles; ++i) {
        cfgIgnitionAngles_[i].store(0.0f, std::memory_order_relaxed);
    }
    // Sensible 4-cylinder 4-stroke defaults until setConfig() arrives.
    cfgIgnitionAngles_[0].store(0.0f, std::memory_order_relaxed);
    cfgIgnitionAngles_[1].store(180.0f, std::memory_order_relaxed);
    cfgIgnitionAngles_[2].store(360.0f, std::memory_order_relaxed);
    cfgIgnitionAngles_[3].store(540.0f, std::memory_order_relaxed);
    for (int i = 0; i < kTelemetryWaveformSize; ++i) {
        waveRing_[i].store(0.0f, std::memory_order_relaxed);
    }
}

void EngineSynth::prepare(int32_t sampleRate, int32_t channelCount) noexcept {
    if (sampleRate <= 0) sampleRate = 48000;
    sampleRate_ = sampleRate;
    channelCount_ = channelCount > 0 ? channelCount : 1;

    exhaust_.prepare(sampleRate_);

    const float sr = static_cast<float>(sampleRate_);
    throttleSmoothCoef_ = clampf(1.0f - std::exp(-1.0f / (0.030f * sr)), 0.0f, 1.0f);
    gainSmoothCoef_ = clampf(1.0f - std::exp(-1.0f / (0.020f * sr)), 0.0f, 1.0f);
    blipSmoothCoef_ = clampf(1.0f - std::exp(-1.0f / (0.012f * sr)), 0.0f, 1.0f);
    ignitionEnvDecay_ = std::exp(-1.0f / (0.008f * sr));
    popEnvDecay_ = std::exp(-1.0f / (0.035f * sr));

    // Reset audio-thread state.
    rpm_ = kIdleRpm;
    speedMps_ = 0.0f;
    gear_ = 0;
    fuelCut_ = 0.0f;
    fuelCutActive_ = false;
    controlCounter_ = 0;

    crankAngle_ = 0.0;
    ignitionEnv_ = 0.0f;
    firingPhase_ = 0.0f;
    crankSinePhase_ = 0.0f;
    popEnv_ = 0.0f;
    popHoldSamples_ = 0;
    popHoldTarget_ = 0;
    multiPopDelay_ = 0;
    multiPopCount_ = 0;
    lcgState_ = 0x12345678u;
    fireNoise_ = 0.0f;

    decimateStride_ = std::max(1, sampleRate_ / 8000);
    decimateCounter_ = 0;
    decimateAccum_ = 0.0f;
    localWaveWrite_ = 0;
    waveWriteCount_.store(0, std::memory_order_release);
    for (int i = 0; i < kTelemetryWaveformSize; ++i) {
        waveRing_[i].store(0.0f, std::memory_order_relaxed);
    }

    telemRpm_.store(rpm_, std::memory_order_relaxed);
    telemLoad_.store(0.0f, std::memory_order_relaxed);
    telemGear_.store(0, std::memory_order_relaxed);
    telemRevLimit_.store(0, std::memory_order_relaxed);
    telemBackfire_.store(0, std::memory_order_relaxed);

    throttleTarget_ = 0.0f;
    smoothedThrottle_ = 0.0f;
    blipTarget_ = false;
    smoothedBlip_ = 0.0f;
    masterGainTarget_ = clampf(ctlMasterGain_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    smoothedGain_ = masterGainTarget_;

    // Force config reload on the first audio block.
    lastConfigVersion_ = 0xFFFFFFFFu;
    prepared_ = true;
}

void EngineSynth::setConfig(int cylinders, bool twoStroke, const float* ignitionAnglesDeg,
                            int angleCount, int exhaustType, int defaultGear,
                            bool ignitionEnabled, float redlineRpm) noexcept {
    cfgCylinders_.store(clampi(cylinders, 1, kMaxCylinders), std::memory_order_relaxed);
    cfgTwoStroke_.store(twoStroke, std::memory_order_relaxed);
    const int count = clampi(angleCount, 0, kMaxIgnitionAngles);
    cfgAngleCount_.store(count, std::memory_order_relaxed);
    for (int i = 0; i < kMaxIgnitionAngles; ++i) {
        float a = 0.0f;
        if (ignitionAnglesDeg != nullptr && i < count) a = ignitionAnglesDeg[i];
        cfgIgnitionAngles_[i].store(a, std::memory_order_relaxed);
    }
    cfgExhaustType_.store(clampi(exhaustType, 0, 3), std::memory_order_relaxed);
    cfgDefaultGear_.store(clampi(defaultGear, 0, kNumGears), std::memory_order_relaxed);
    cfgIgnitionEnabled_.store(ignitionEnabled, std::memory_order_relaxed);
    cfgRedlineRpm_.store(clampf(redlineRpm, 1000.0f, 20000.0f), std::memory_order_relaxed);
    configVersion_.fetch_add(1, std::memory_order_release);
}

void EngineSynth::setControls(float throttle, int gear, bool ignitionEnabled,
                              float masterGain, bool blip) noexcept {
    ctlThrottle_.store(clampf(throttle, 0.0f, 1.0f), std::memory_order_relaxed);
    ctlGear_.store(clampi(gear, 0, kNumGears), std::memory_order_relaxed);
    ctlIgnitionEnabled_.store(ignitionEnabled, std::memory_order_relaxed);
    ctlMasterGain_.store(clampf(masterGain, 0.0f, 1.0f), std::memory_order_relaxed);
    ctlBlip_.store(blip, std::memory_order_relaxed);
}

void EngineSynth::applyConfigIfChanged() noexcept {
    const uint32_t v = configVersion_.load(std::memory_order_acquire);
    if (v == lastConfigVersion_) return;
    lastConfigVersion_ = v;

    localCylinders_ = clampi(cfgCylinders_.load(std::memory_order_relaxed), 1, kMaxCylinders);
    localTwoStroke_ = cfgTwoStroke_.load(std::memory_order_relaxed);
    localAngleCount_ = clampi(cfgAngleCount_.load(std::memory_order_relaxed), 0, kMaxIgnitionAngles);
    for (int i = 0; i < kMaxIgnitionAngles; ++i) {
        localAngles_[i] = (i < localAngleCount_)
                                  ? cfgIgnitionAngles_[i].load(std::memory_order_relaxed)
                                  : 0.0f;
    }
    localDefaultGear_ = clampi(cfgDefaultGear_.load(std::memory_order_relaxed), 0, kNumGears);
    localCfgIgnition_ = cfgIgnitionEnabled_.load(std::memory_order_relaxed);
    localRedlineRpm_ = clampf(cfgRedlineRpm_.load(std::memory_order_relaxed), 1000.0f, 20000.0f);
    exhaust_.setPreset(clampi(cfgExhaustType_.load(std::memory_order_relaxed), 0, 3));
}

float EngineSynth::torqueFactor(float rpm) const noexcept {
    if (rpm < 1000.0f) return 0.55f + 0.10f * (rpm / 1000.0f);
    if (rpm < 5200.0f) {
        const float t = (rpm - 1000.0f) / 4200.0f;
        return 0.65f + 0.35f * std::sin(0.5f * kPi * t);
    }
    if (rpm < 7000.0f) return 1.0f - 0.35f * ((rpm - 5200.0f) / 1800.0f);
    if (rpm < 10000.0f) return 0.65f - 0.25f * ((rpm - 7000.0f) / 3000.0f);
    return 0.35f;
}

uint32_t EngineSynth::nextLcg() noexcept {
    lcgState_ = lcgState_ * 1664525u + 1013904223u;
    return lcgState_;
}

void EngineSynth::updatePhysics(float effThrottle, bool ignitionEnabled) noexcept {
    const float dt = static_cast<float>(kControlTickSamples) / static_cast<float>(sampleRate_);
    const float redline = clampf(localRedlineRpm_, 1000.0f, 20000.0f);

    // Rev limiter with hysteresis.
    if (!ignitionEnabled) {
        fuelCutActive_ = false;
    } else if (rpm_ >= redline) {
        fuelCutActive_ = true;
    } else if (fuelCutActive_ && rpm_ <= redline - 300.0f) {
        fuelCutActive_ = false;
    }
    fuelCut_ = fuelCutActive_ ? 1.0f : 0.0f;

    // Engine torque at crank (Nm).
    float torque = 0.0f;
    if (ignitionEnabled && !fuelCutActive_) {
        torque = torqueFactor(rpm_) * 300.0f * effThrottle;
        if (rpm_ < kIdleRpm + 200.0f) {
            torque += std::max(0.0f, kIdleRpm - rpm_) * 0.18f + 8.0f;
        }
    }
    const float friction = 10.0f + 0.0055f * rpm_;

    const bool gearEngaged = (gear_ >= 1 && gear_ <= kNumGears);

    if (!gearEngaged) {
        const float inertia = 0.30f;
        if (ignitionEnabled) {
            const float dOmega = (torque - friction) / inertia;
            const float omega = rpm_ * kTwoPi / 60.0f + dOmega * dt;
            rpm_ = omega * 60.0f / kTwoPi;
            if (rpm_ < kIdleRpm * 0.9f && effThrottle < 0.02f) {
                // settle at idle instead of stalling
                rpm_ = std::max(rpm_, kIdleRpm * 0.9f);
            }
        } else {
            rpm_ = rpm_ - 2600.0f * dt;
        }
        if (speedMps_ > 0.0f) {
            const float decel = 0.6f + 0.02f * speedMps_ * speedMps_;
            speedMps_ = std::max(0.0f, speedMps_ - decel * dt);
        }
    } else {
        const float ratio = kGearRatios[gear_ - 1] * kFinalDrive;
        float force = torque * ratio * kDrivetrainEff / kWheelRadius;
        const float maxForce = 7500.0f;
        if (force > maxForce) force = maxForce;

        const float drag = 0.42f * speedMps_ * speedMps_;
        const float rolling = speedMps_ > 0.05f ? 130.0f : 0.0f;
        const float engineBrake = (speedMps_ > 0.05f)
                                          ? friction * ratio * 0.35f / kWheelRadius
                                          : 0.0f;
        const float accel = (force - (drag + rolling + engineBrake)) / kVehicleMass;
        speedMps_ = std::max(0.0f, speedMps_ + accel * dt);

        const float wheelRpm = (speedMps_ / (kTwoPi * kWheelRadius)) * 60.0f;
        const float coupledRpm = wheelRpm * ratio;

        if (!ignitionEnabled) {
            rpm_ = rpm_ - 2600.0f * dt;
        } else if (coupledRpm >= kIdleRpm) {
            rpm_ = coupledRpm;
        } else {
            // Clutch slip / launch region: rev toward idle + throttle.
            const float target = kIdleRpm + effThrottle * 1800.0f;
            rpm_ += (target - rpm_) * std::min(1.0f, 4.0f * dt);
            if (rpm_ < kIdleRpm) {
                rpm_ += (kIdleRpm - rpm_) * std::min(1.0f, 6.0f * dt);
            }
        }
    }

    const float maxRpm = std::min(20000.0f, redline * 1.15f);
    rpm_ = clampf(rpm_, 0.0f, maxRpm);
}

void EngineSynth::render(float* interleavedOut, int32_t numFrames) noexcept {
    if (interleavedOut == nullptr || numFrames <= 0) return;
    if (!prepared_) {
        const int ch = channelCount_ > 0 ? channelCount_ : 1;
        const int32_t total = numFrames * ch;
        for (int32_t i = 0; i < total; ++i) interleavedOut[i] = 0.0f;
        return;
    }

    applyConfigIfChanged();

    // Block-level control targets (lock-free atomic reads).
    throttleTarget_ = clampf(ctlThrottle_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    masterGainTarget_ = clampf(ctlMasterGain_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    blipTarget_ = ctlBlip_.load(std::memory_order_relaxed);

    const float dt = 1.0f / static_cast<float>(sampleRate_);
    const float cycleDeg = localTwoStroke_ ? 360.0f : 720.0f;
    const int32_t channels = channelCount_;

    for (int32_t frame = 0; frame < numFrames; ++frame) {
        // ---- Per-sample parameter smoothing ----
        smoothedThrottle_ += throttleSmoothCoef_ * (throttleTarget_ - smoothedThrottle_);
        const float blipTarget = blipTarget_ ? 1.0f : 0.0f;
        smoothedBlip_ += blipSmoothCoef_ * (blipTarget - smoothedBlip_);
        smoothedGain_ += gainSmoothCoef_ * (masterGainTarget_ - smoothedGain_);

        const float effThrottle = clampf(std::max(smoothedThrottle_, 0.85f * smoothedBlip_), 0.0f, 1.0f);

        // ---- Control-rate physics (every 16 samples) ----
        if (controlCounter_ <= 0) {
            controlCounter_ = kControlTickSamples;
            const bool ignitionEnabled =
                    localCfgIgnition_ && ctlIgnitionEnabled_.load(std::memory_order_relaxed);
            gear_ = clampi(ctlGear_.load(std::memory_order_relaxed), 0, kNumGears);
            updatePhysics(effThrottle, ignitionEnabled);

            // Overrun backfire / pop triggering.
            if (ignitionEnabled && !fuelCutActive_ && effThrottle < 0.08f && rpm_ > 3200.0f) {
                const float pf = exhaust_.popFactor();
                const float prob = 0.0016f * (0.35f + pf);
                const uint32_t r = nextLcg();
                if ((r & 0xFFFFu) < static_cast<uint32_t>(prob * 65536.0f)) {
                    popEnv_ = 1.0f + 0.3f * pf;
                    popHoldTarget_ = static_cast<int>(0.12f * static_cast<float>(sampleRate_));
                    popHoldSamples_ = popHoldTarget_;
                    if ((nextLcg() & 7u) < 3u) {
                        multiPopCount_ = 1 + static_cast<int>(nextLcg() % 2u);
                        multiPopDelay_ = static_cast<int>(
                                (0.035f + 0.015f * static_cast<float>(nextLcg() & 3u)) *
                                static_cast<float>(sampleRate_));
                    }
                }
            }

            telemRpm_.store(rpm_, std::memory_order_relaxed);
            telemLoad_.store(effThrottle, std::memory_order_relaxed);
            telemGear_.store(gear_, std::memory_order_relaxed);
            telemRevLimit_.store(fuelCutActive_ ? 1 : 0, std::memory_order_relaxed);
            telemBackfire_.store((popHoldSamples_ > 0 || popEnv_ > 0.05f) ? 1 : 0,
                                 std::memory_order_relaxed);
        }
        --controlCounter_;

        const bool ignitionEnabled =
                localCfgIgnition_ && ctlIgnitionEnabled_.load(std::memory_order_relaxed);

        // ---- Crank phase & ignition angle events ----
        const double prevAngle = crankAngle_;
        double curAngle = prevAngle +
                          (static_cast<double>(rpm_) / 60.0) * static_cast<double>(cycleDeg) *
                                  static_cast<double>(dt);
        if (curAngle >= static_cast<double>(cycleDeg)) {
            curAngle = std::fmod(curAngle, static_cast<double>(cycleDeg));
        }
        if (curAngle < 0.0) curAngle = 0.0;
        crankAngle_ = curAngle;

        float fired = 0.0f;
        if (localAngleCount_ > 0) {
            for (int i = 0; i < localAngleCount_; ++i) {
                float a = std::fmod(localAngles_[i], cycleDeg);
                if (a < 0.0f) a += cycleDeg;
                bool crossed;
                if (curAngle >= prevAngle) {
                    crossed = (static_cast<double>(a) > prevAngle &&
                               static_cast<double>(a) <= curAngle);
                } else {
                    crossed = (static_cast<double>(a) > prevAngle ||
                               static_cast<double>(a) <= curAngle);
                }
                if (crossed) fired += 1.0f;
            }
        }

        if (fired > 0.0f && ignitionEnabled && !fuelCutActive_) {
            const float f = std::min(fired, 3.0f);
            ignitionEnv_ = std::min(ignitionEnv_ + 0.85f * f, 2.5f);
            const float sign = (nextLcg() & 1u) ? 1.0f : -1.0f;
            fireNoise_ += sign * 0.65f * std::min(f, 2.0f);
        }
        ignitionEnv_ *= ignitionEnvDecay_;
        fireNoise_ *= ignitionEnvDecay_;

        // ---- Continuous excitation ----
        const float cylinders = static_cast<float>(localCylinders_);
        const float firingFreq =
                (rpm_ / 60.0f) * (localTwoStroke_ ? cylinders : cylinders * 0.5f);
        firingPhase_ += firingFreq * dt;
        if (firingPhase_ >= 1.0f) firingPhase_ -= std::floor(firingPhase_);
        if (firingPhase_ < 0.0f) firingPhase_ = 0.0f;
        const float firingSaw = 1.0f - 2.0f * firingPhase_;

        const float crankFreq = rpm_ / 60.0f;
        crankSinePhase_ += crankFreq * dt;
        if (crankSinePhase_ >= 1.0f) crankSinePhase_ -= std::floor(crankSinePhase_);
        const float crankSine = std::sin(kTwoPi * crankSinePhase_);

        const bool engineOn = ignitionEnabled && rpm_ > 30.0f;
        const float loadScale = 0.35f + 0.65f * effThrottle;

        // LCG white-ish noise in [-1, 1).
        const float noise =
                static_cast<float>(static_cast<int32_t>(nextLcg() >> 8) - 8388608) *
                (1.0f / 8388608.0f);

        float excitation = 0.0f;
        if (engineOn) {
            float core = firingSaw * 0.55f + ignitionEnv_ * 0.9f + fireNoise_ +
                         noise * (0.06f + 0.10f * effThrottle) + crankSine * 0.15f;
            const float amp = (fuelCutActive_ ? 0.15f : 1.0f) * loadScale;
            excitation = core * amp;
        }

        // Backfire/overrun pops.
        if (popHoldSamples_ > 0) --popHoldSamples_;
        if (multiPopCount_ > 0) {
            if (--multiPopDelay_ <= 0) {
                popEnv_ = std::max(popEnv_, 0.85f);
                popHoldSamples_ = popHoldTarget_;
                --multiPopCount_;
                multiPopDelay_ = static_cast<int>(0.04f * static_cast<float>(sampleRate_));
            }
        }
        if (popEnv_ > 0.001f && engineOn && !fuelCutActive_) {
            const float pf = exhaust_.popFactor();
            const float popNoise =
                    static_cast<float>(static_cast<int32_t>(nextLcg() >> 8) - 8388608) *
                    (1.0f / 8388608.0f);
            excitation += (popNoise * 1.6f + (popEnv_ > 0.7f ? 0.9f : -0.15f)) * popEnv_ *
                          (0.45f + 1.5f * pf);
        }
        popEnv_ *= popEnvDecay_;

        // ---- Exhaust DSP + mix ----
        const float wet = exhaust_.process(excitation);
        const float mixed = fastTanh(wet * 1.25f + excitation * 0.20f);
        const float outSample = clampf(mixed * smoothedGain_, -1.0f, 1.0f);

        for (int32_t ch = 0; ch < channels; ++ch) {
            interleavedOut[frame * channels + ch] = outSample;
        }

        // ---- Waveform telemetry decimation ----
        decimateAccum_ += outSample;
        if (++decimateCounter_ >= decimateStride_) {
            const float avg = decimateAccum_ / static_cast<float>(decimateStride_);
            decimateAccum_ = 0.0f;
            decimateCounter_ = 0;
            const uint32_t pos = localWaveWrite_ & (kTelemetryWaveformSize - 1);
            waveRing_[pos].store(avg, std::memory_order_relaxed);
            ++localWaveWrite_;
            waveWriteCount_.store(localWaveWrite_, std::memory_order_release);
        }
    }
}

void EngineSynth::readTelemetry(float* out) const noexcept {
    if (out == nullptr) return;
    out[0] = telemRpm_.load(std::memory_order_relaxed);
    out[1] = clampf(telemLoad_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    out[2] = static_cast<float>(telemGear_.load(std::memory_order_relaxed));
    out[3] = telemRevLimit_.load(std::memory_order_relaxed) ? 1.0f : 0.0f;
    out[4] = telemBackfire_.load(std::memory_order_relaxed) ? 1.0f : 0.0f;
    out[5] = 0.0f;
    out[6] = 0.0f;
    out[7] = 0.0f;

    const uint32_t total = waveWriteCount_.load(std::memory_order_acquire);
    for (int i = 0; i < kTelemetryWaveformSize; ++i) {
        const int64_t seq = static_cast<int64_t>(total) - kTelemetryWaveformSize + i;
        float v = 0.0f;
        if (seq >= 0) {
            const uint32_t idx = static_cast<uint32_t>(seq) & (kTelemetryWaveformSize - 1);
            v = waveRing_[idx].load(std::memory_order_relaxed);
        }
        out[kTelemetryWaveformOffset + i] = v;
    }
}
