#include "EngineSynth.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;
// Wider sportbike gear ratio spread so every upshift drops & every downshift jumps distinctly:
// 1->2 (-30%), 2->3 (-27%), 3->4 (-24%), 4->5 (-23%), 5->6 (-22%).
constexpr float kGearRatios[6] = {3.40f, 2.38f, 1.74f, 1.32f, 1.02f, 0.80f};
constexpr float kFinalDrive = 7.8f;
constexpr float kWheelRadius = 0.315f;
constexpr float kVehicleMass = 280.0f;  // 摩托車含騎士
constexpr float kDrivetrainEff = 0.9f;

inline float clampf(float v, float lo, float hi) noexcept {
    return v < lo ? lo : (v > hi ? hi : v);
}

inline int clampi(int v, int lo, int hi) noexcept {
    return v < lo ? lo : (v > hi ? hi : v);
}

inline float onePoleLpCoef(float hz, float sr) noexcept {
    return clampf(1.0f - std::exp(-kTwoPi * hz / sr), 0.005f, 1.0f);
}

inline float onePoleHpAlpha(float hz, float sr) noexcept {
    return clampf(std::exp(-kTwoPi * hz / sr), 0.0f, 0.999f);
}
}  // namespace

void EngineSynth::DcBlocker::prepare(float cutoffHz, float sampleRate) noexcept {
    const float sr = sampleRate > 1.0f ? sampleRate : 48000.0f;
    r = clampf(std::exp(-kTwoPi * cutoffHz / sr), 0.90f, 0.9995f);
    reset();
}

EngineSynth::EngineSynth() noexcept {
    for (int i = 0; i < kMaxIgnitionAngles; ++i) {
        cfgIgnitionAngles_[i].store(0.0f, std::memory_order_relaxed);
    }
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
    // ~28 Hz DC blockers eliminate unipolar buildup and keep waveform centered at 0.
    preExhaustDc_.prepare(28.0f, sr);
    masterDc_.prepare(26.0f, sr);

    throttleSmoothCoef_ = clampf(1.0f - std::exp(-1.0f / (0.020f * sr)), 0.0f, 1.0f);
    gainSmoothCoef_ = clampf(1.0f - std::exp(-1.0f / (0.020f * sr)), 0.0f, 1.0f);
    paramSmoothCoef_ = clampf(1.0f - std::exp(-1.0f / (0.018f * sr)), 0.0f, 1.0f);

    // Anti-pop smoothers for rev limiter gate (~2.0 ms), ignition toggle (~6 ms), backfire onset (~1.5 ms).
    sparkGateSmoothCoef_ = clampf(1.0f - std::exp(-1.0f / (0.0025f * sr)), 0.005f, 1.0f);
    ignitionMixCoef_ = clampf(1.0f - std::exp(-1.0f / (0.0060f * sr)), 0.002f, 1.0f);
    popSigSmoothCoef_ = clampf(1.0f - std::exp(-1.0f / (0.0020f * sr)), 0.01f, 1.0f);

    // ~0.48 ms attack keeps ignition crisp while eliminating digital crackling/aliasing.
    ignitionAttackCoef_ = clampf(1.0f - std::exp(-1.0f / (0.00048f * sr)), 0.015f, 1.0f);

    // Combustion crack transient bandpass (~520-3400 Hz).
    crackDecay_ = std::exp(-1.0f / (0.0034f * sr));
    crackHpCoef_ = onePoleHpAlpha(520.0f, sr);
    crackLpCoef_ = onePoleLpCoef(3400.0f, sr);

    // Exhaust gas flow noise bandpass (~550-2400 Hz), pulse-modulated per firing.
    flowHpCoef_ = onePoleHpAlpha(550.0f, sr);
    flowLpCoef_ = onePoleLpCoef(2400.0f, sr);

    // Throttle-dependent airbox intake roar (~850-2800 Hz bandpass).
    intakeHpCoef_ = onePoleHpAlpha(850.0f, sr);
    intakeLpCoef_ = onePoleLpCoef(2800.0f, sr);

    // Shorter, punchier backfire decay so consecutive pops never smear into mud.
    popEnvDecay_ = std::exp(-1.0f / (0.024f * sr));
    popCrackDecay_ = std::exp(-1.0f / (0.0055f * sr));

    localIdleRpm_ = clampf(cfgIdleRpm_.load(std::memory_order_relaxed), 900.0f, 2500.0f);
    localDefaultGear_ = clampi(cfgDefaultGear_.load(std::memory_order_relaxed), 1, kNumGears);
    localRevResponse_ = clampf(cfgRevResponse_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localEngineBrakeIntensity_ =
            clampf(cfgEngineBrakeIntensity_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localRevLimitFreqHz_ =
            clampf(cfgRevLimitFreqHz_.load(std::memory_order_relaxed), 10.0f, 25.0f);
    localCombustionCrispness_ =
            clampf(cfgCombustionCrispness_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localExhaustFlow_ = clampf(cfgExhaustFlow_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localToneThickness_ = clampf(cfgToneThickness_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localExhaustFreqHz_ = clampf(cfgExhaustFreqHz_.load(std::memory_order_relaxed), 55.0f, 200.0f);
    localExhaustResonance_ =
            clampf(cfgExhaustResonance_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localExhaustOpenness_ =
            clampf(cfgExhaustOpenness_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localHighRpmHowl_ = clampf(cfgHighRpmHowl_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localIntakeRoar_ = clampf(cfgIntakeRoar_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localExhaustBass_ = clampf(cfgExhaustBass_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localBackfireEnabled_ = cfgBackfireEnabled_.load(std::memory_order_relaxed);
    localBackfireFrequency_ =
            clampf(cfgBackfireFrequency_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localBackfireIntensity_ =
            clampf(cfgBackfireIntensity_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localBackfireTone_ = clampf(cfgBackfireTone_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localBackfireMaxPops_ = clampi(cfgBackfireMaxPops_.load(std::memory_order_relaxed), 1, 5);

    smoothedRevResponse_ = localRevResponse_;
    smoothedEngineBrake_ = localEngineBrakeIntensity_;
    smoothedRevLimitFreqHz_ = localRevLimitFreqHz_;
    smoothedCombustionCrispness_ = localCombustionCrispness_;
    smoothedExhaustFlow_ = localExhaustFlow_;
    smoothedToneThickness_ = localToneThickness_;
    smoothedHighRpmHowl_ = localHighRpmHowl_;
    smoothedIntakeRoar_ = localIntakeRoar_;
    smoothedExhaustBass_ = localExhaustBass_;
    smoothedBackfireFreq_ = localBackfireFrequency_;
    smoothedBackfireIntensity_ = localBackfireIntensity_;
    smoothedBackfireTone_ = localBackfireTone_;

    sparkGateSmooth_ = 1.0f;
    ignitionMix_ = 1.0f;
    popSigSmooth_ = 0.0f;

    const float initLpHz = 520.0f * std::pow(9600.0f / 520.0f, smoothedToneThickness_);
    masterLpCoef_ = onePoleLpCoef(initLpHz, sr);
    masterMakeupGain_ = 1.85f;

    const float initPopLpHz = 420.0f * std::pow(1800.0f / 420.0f, smoothedBackfireTone_);
    popLpCoef_ = onePoleLpCoef(initPopLpHz, sr);

    rpm_ = localIdleRpm_;
    speedMps_ = 0.0f;
    gear_ = localDefaultGear_;
    prevGear_ = localDefaultGear_;
    shiftBlendTimer_ = 0.0f;
    clutchLocked_ = false;
    lastShiftWasDownshift_ = false;
    shiftTargetRpm_ = 0.0f;
    shiftTargetTimer_ = 0.0f;
    autoBlipTimer_ = 0.0f;
    autoBlipDuration_ = 0.18f;
    autoBlipPeak_ = 0.72f;
    upshiftDipTimer_ = 0.0f;
    upshiftRecoveryTarget_ = 0.0f;
    upshiftRecoveryRate_ = 1.0f;

    revLimitActive_ = false;
    revLimitGateOpen_ = true;
    prevRevLimitGateOpen_ = true;
    revLimitPhase_ = 0.0f;
    mechOverRevTimer_ = 0.0f;
    overRevPopsLeft_ = 0;
    overRevPopCooldown_ = 0.0f;
    backfireUiHoldSamples_ = 0;
    blockLpState_ = 0.0f;
    turbLpState_ = 0.0f;
    controlCounter_ = 0;

    crankAngle_ = 0.0;
    ignitionFast_ = 0.0f;
    ignitionSlow_ = 0.0f;
    ignitionSmooth_ = 0.0f;
    pulseJitterDecay_ = 1.0f;
    lastPulseAmp_ = 1.0f;

    thumpPhase_ = 0.0f;
    thumpEnv_ = 0.0f;
    thumpFreqHz_ = 115.0f;

    crackEnv_ = 0.0f;
    crackHpPrevIn_ = 0.0f;
    crackHpState_ = 0.0f;
    crackLpState_ = 0.0f;

    flowHpPrevIn_ = 0.0f;
    flowHpState_ = 0.0f;
    flowLpState_ = 0.0f;
    flowPulseEnv_ = 0.0f;

    intakeHpPrevIn_ = 0.0f;
    intakeHpState_ = 0.0f;
    intakeLpState_ = 0.0f;

    fireIndex_ = 0;
    {
        double sum = 0.0;
        for (int i = 0; i < kCombustionTableSize; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(kCombustionTableSize);
            // Asymmetric real-world cylinder pressure pulse: sharp combustion rise, rounded expansion tail.
            const float rise = 1.0f - std::exp(-t * 18.0f);
            const float decay = std::exp(-t * 4.2f);
            const float body = rise * decay * (1.0f + 0.35f * std::sin(kTwoPi * t * 2.0f));
            const float val = body - 0.12f * std::sin(kTwoPi * t);
            combustionTable_[i] = val;
            sum += val;
        }
        const float mean = static_cast<float>(sum / static_cast<double>(kCombustionTableSize));
        float maxAbs = 0.001f;
        for (int i = 0; i < kCombustionTableSize; ++i) {
            combustionTable_[i] -= mean;
            if (std::fabs(combustionTable_[i]) > maxAbs) maxAbs = std::fabs(combustionTable_[i]);
        }
        for (int i = 0; i < kCombustionTableSize; ++i) {
            combustionTable_[i] /= maxAbs;
        }
    }
    firingPhase_ = 0.0f;
    crankSinePhase_ = 0.0f;
    subOctavePhase_ = 0.0f;

    popEnv_ = 0.0f;
    popCrackEnv_ = 0.0f;
    popBoomPhase_ = 0.0f;
    popBoomFreqHz_ = 135.0f;
    popLpState1_ = 0.0f;
    popLpState2_ = 0.0f;
    popSmooth_ = 0.0f;
    popHoldSamples_ = 0;
    popHoldTarget_ = 0;
    multiPopDelay_ = 0;
    multiPopCount_ = 0;
    lcgState_ = 0x12345678u;
    masterLpState_ = 0.0f;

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
    telemGear_.store(gear_, std::memory_order_relaxed);
    telemRevLimit_.store(0, std::memory_order_relaxed);
    telemBackfire_.store(0, std::memory_order_relaxed);

    throttleTarget_ = 0.0f;
    smoothedThrottle_ = 0.0f;
    masterGainTarget_ = clampf(ctlMasterGain_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    smoothedGain_ = masterGainTarget_;

    lastConfigVersion_ = 0xFFFFFFFFu;
    prepared_ = true;
}

void EngineSynth::setConfig(int cylinders, const float* ignitionAnglesDeg, int angleCount,
                            int defaultGear, bool ignitionEnabled, float redlineRpm,
                            float idleRpm, float revResponse, float engineBrakeIntensity,
                            float revLimitFreqHz, float combustionCrispness,
                            float exhaustFlow, float toneThickness, float exhaustFreqHz,
                            float exhaustResonance, float exhaustOpenness,
                            float highRpmHowl, float intakeRoar, float exhaustBass,
                            bool backfireEnabled, float backfireFrequency,
                            float backfireIntensity, float backfireTone,
                            int backfireMaxPops) noexcept {
    cfgCylinders_.store(clampi(cylinders, 1, kMaxCylinders), std::memory_order_relaxed);
    const int count = clampi(angleCount, 0, kMaxIgnitionAngles);
    cfgAngleCount_.store(count, std::memory_order_relaxed);
    for (int i = 0; i < kMaxIgnitionAngles; ++i) {
        float a = 0.0f;
        if (ignitionAnglesDeg != nullptr && i < count) a = ignitionAnglesDeg[i];
        cfgIgnitionAngles_[i].store(a, std::memory_order_relaxed);
    }
    cfgDefaultGear_.store(clampi(defaultGear, 1, kNumGears), std::memory_order_relaxed);
    cfgIgnitionEnabled_.store(ignitionEnabled, std::memory_order_relaxed);
    cfgRedlineRpm_.store(clampf(redlineRpm, 4000.0f, 20000.0f), std::memory_order_relaxed);
    cfgIdleRpm_.store(clampf(idleRpm, 900.0f, 2500.0f), std::memory_order_relaxed);
    cfgRevResponse_.store(clampf(revResponse, 0.0f, 1.0f), std::memory_order_relaxed);
    cfgEngineBrakeIntensity_.store(clampf(engineBrakeIntensity, 0.0f, 1.0f),
                                   std::memory_order_relaxed);
    cfgRevLimitFreqHz_.store(clampf(revLimitFreqHz, 10.0f, 25.0f), std::memory_order_relaxed);
    cfgCombustionCrispness_.store(clampf(combustionCrispness, 0.0f, 1.0f),
                                  std::memory_order_relaxed);
    cfgExhaustFlow_.store(clampf(exhaustFlow, 0.0f, 1.0f), std::memory_order_relaxed);
    cfgToneThickness_.store(clampf(toneThickness, 0.0f, 1.0f), std::memory_order_relaxed);
    cfgExhaustFreqHz_.store(clampf(exhaustFreqHz, 55.0f, 200.0f), std::memory_order_relaxed);
    cfgExhaustResonance_.store(clampf(exhaustResonance, 0.0f, 1.0f), std::memory_order_relaxed);
    cfgExhaustOpenness_.store(clampf(exhaustOpenness, 0.0f, 1.0f), std::memory_order_relaxed);
    cfgHighRpmHowl_.store(clampf(highRpmHowl, 0.0f, 1.0f), std::memory_order_relaxed);
    cfgIntakeRoar_.store(clampf(intakeRoar, 0.0f, 1.0f), std::memory_order_relaxed);
    cfgExhaustBass_.store(clampf(exhaustBass, 0.0f, 1.0f), std::memory_order_relaxed);
    cfgBackfireEnabled_.store(backfireEnabled, std::memory_order_relaxed);
    cfgBackfireFrequency_.store(clampf(backfireFrequency, 0.0f, 1.0f), std::memory_order_relaxed);
    cfgBackfireIntensity_.store(clampf(backfireIntensity, 0.0f, 1.0f), std::memory_order_relaxed);
    cfgBackfireTone_.store(clampf(backfireTone, 0.0f, 1.0f), std::memory_order_relaxed);
    cfgBackfireMaxPops_.store(clampi(backfireMaxPops, 1, 5), std::memory_order_relaxed);
    configVersion_.fetch_add(1, std::memory_order_release);
}

void EngineSynth::setControls(float throttle, int gear, bool ignitionEnabled,
                              float masterGain) noexcept {
    ctlThrottle_.store(clampf(throttle, 0.0f, 1.0f), std::memory_order_relaxed);
    ctlGear_.store(clampi(gear, 0, kNumGears), std::memory_order_relaxed);
    ctlIgnitionEnabled_.store(ignitionEnabled, std::memory_order_relaxed);
    ctlMasterGain_.store(clampf(masterGain, 0.0f, 1.0f), std::memory_order_relaxed);
}

void EngineSynth::applyConfigIfChanged() noexcept {
    const uint32_t v = configVersion_.load(std::memory_order_acquire);
    if (v == lastConfigVersion_) return;
    lastConfigVersion_ = v;

    localCylinders_ = clampi(cfgCylinders_.load(std::memory_order_relaxed), 1, kMaxCylinders);
    localAngleCount_ = clampi(cfgAngleCount_.load(std::memory_order_relaxed), 0, kMaxIgnitionAngles);
    for (int i = 0; i < kMaxIgnitionAngles; ++i) {
        localAngles_[i] = (i < localAngleCount_)
                                  ? cfgIgnitionAngles_[i].load(std::memory_order_relaxed)
                                  : 0.0f;
    }
    localDefaultGear_ = clampi(cfgDefaultGear_.load(std::memory_order_relaxed), 1, kNumGears);
    localCfgIgnition_ = cfgIgnitionEnabled_.load(std::memory_order_relaxed);
    localRedlineRpm_ = clampf(cfgRedlineRpm_.load(std::memory_order_relaxed), 4000.0f, 20000.0f);
    localIdleRpm_ = clampf(cfgIdleRpm_.load(std::memory_order_relaxed), 900.0f, 2500.0f);
    localRevResponse_ = clampf(cfgRevResponse_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localEngineBrakeIntensity_ =
            clampf(cfgEngineBrakeIntensity_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localRevLimitFreqHz_ =
            clampf(cfgRevLimitFreqHz_.load(std::memory_order_relaxed), 10.0f, 25.0f);
    localCombustionCrispness_ =
            clampf(cfgCombustionCrispness_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localExhaustFlow_ = clampf(cfgExhaustFlow_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localToneThickness_ = clampf(cfgToneThickness_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localExhaustFreqHz_ = clampf(cfgExhaustFreqHz_.load(std::memory_order_relaxed), 55.0f, 200.0f);
    localExhaustResonance_ =
            clampf(cfgExhaustResonance_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localExhaustOpenness_ =
            clampf(cfgExhaustOpenness_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localHighRpmHowl_ = clampf(cfgHighRpmHowl_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localIntakeRoar_ = clampf(cfgIntakeRoar_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localExhaustBass_ = clampf(cfgExhaustBass_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localBackfireEnabled_ = cfgBackfireEnabled_.load(std::memory_order_relaxed);
    localBackfireFrequency_ =
            clampf(cfgBackfireFrequency_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localBackfireIntensity_ =
            clampf(cfgBackfireIntensity_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localBackfireTone_ = clampf(cfgBackfireTone_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    localBackfireMaxPops_ = clampi(cfgBackfireMaxPops_.load(std::memory_order_relaxed), 1, 5);
}

float EngineSynth::torqueFactor(float rpm) const noexcept {
    // High-revving sportbike torque curve tuned to pull strongly all the way to 20,000 RPM.
    if (rpm < 2000.0f) return 0.78f + 0.12f * (rpm / 2000.0f);
    if (rpm < 9500.0f) {
        const float t = (rpm - 2000.0f) / 7500.0f;
        return 0.90f + 0.10f * std::sin(0.5f * kPi * t);
    }
    if (rpm < 15500.0f) {
        return 1.00f - 0.10f * ((rpm - 9500.0f) / 6000.0f);
    }
    if (rpm < 20000.0f) {
        return 0.90f - 0.14f * ((rpm - 15500.0f) / 4500.0f);
    }
    return 0.76f;
}

uint32_t EngineSynth::nextLcg() noexcept {
    lcgState_ = lcgState_ * 1664525u + 1013904223u;
    return lcgState_;
}

float EngineSynth::nextNoise() noexcept {
    return static_cast<float>(static_cast<int32_t>(nextLcg() >> 8) - 8388608) *
           (1.0f / 8388608.0f);
}

void EngineSynth::updatePhysics(float effThrottle, bool ignitionEnabled) noexcept {
    const float dt = static_cast<float>(kControlTickSamples) / static_cast<float>(sampleRate_);
    const float redline = clampf(localRedlineRpm_, 4000.0f, 20000.0f);
    const float idleRpm = clampf(localIdleRpm_, 900.0f, 2500.0f);
    // Pure numerical safety ceiling: allows real mechanical over-rev on downshift!
    const float safetyMaxRpm = std::min(30000.0f, std::max(redline * 1.65f, 26000.0f));
    const bool throttleClosed = (effThrottle < 0.04f);

    // User-tunable rev response multiplier (0.0 -> 0.25x relaxed/heavy, 1.0 -> 1.30x snappy).
    const float revScale = 0.25f + 1.05f * smoothedRevResponse_;

    // Handle gear transitions cleanly: preserve wheel speed (no slipper-clutch clamping!).
    if (gear_ != prevGear_ && prevGear_ >= 1 && gear_ >= 1) {
        const float wheelRpm = (speedMps_ / (kTwoPi * kWheelRadius)) * 60.0f;
        const float oldRatio = kGearRatios[prevGear_ - 1] * kFinalDrive;
        const float newRatio = kGearRatios[gear_ - 1] * kFinalDrive;
        const float stepFactor = newRatio / std::max(oldRatio, 0.1f);
        const float projectedCoupledRpm = wheelRpm * newRatio;
        const bool isDownshift = (gear_ < prevGear_);

        // Unified gear-ratio target calculation for BOTH upshift and downshift:
        // uses the exact same ratio step and smoothly sweeps via clutch/flywheel inertia (~110 ms),
        // never teleporting in a single frame!
        if (isDownshift) {
            const float ratioTarget = std::max(projectedCoupledRpm, rpm_ * stepFactor);
            shiftTargetRpm_ = clampf(ratioTarget, idleRpm, safetyMaxRpm * 0.95f);
            shiftTargetTimer_ = 0.13f;
            if (projectedCoupledRpm > redline) {
                revLimitActive_ = true;
                autoBlipTimer_ = 0.0f;
            } else if (ignitionEnabled && smoothedThrottle_ < 0.35f && projectedCoupledRpm < redline * 0.98f) {
                const float rpmFactor = clampf((std::max(rpm_, projectedCoupledRpm) - idleRpm) / 9000.0f, 0.0f, 1.0f);
                autoBlipDuration_ = 0.16f + 0.05f * rpmFactor;
                autoBlipTimer_ = autoBlipDuration_;
                autoBlipPeak_ = 0.62f + 0.26f * rpmFactor;
            } else {
                autoBlipTimer_ = 0.0f;
            }
            upshiftDipTimer_ = 0.0f;
            shiftBlendTimer_ = 0.13f;
            lastShiftWasDownshift_ = true;
        } else {
            // Upshift: exact symmetric inverse ratio step using the same smooth clutch curve.
            autoBlipTimer_ = 0.0f;
            if (ignitionEnabled && effThrottle < 0.18f && rpm_ <= idleRpm + 260.0f) {
                // Idle upshift: clutch bite momentarily drags RPM below idle,
                // then ECU idle air control recovers at a gear-dependent rate.
                upshiftDipTimer_ = 0.12f + 0.03f * static_cast<float>(gear_ - 1);
                upshiftRecoveryTarget_ = idleRpm;
                upshiftRecoveryRate_ = clampf(2200.0f - 250.0f * static_cast<float>(gear_ - 1), 800.0f, 2200.0f);
                shiftTargetRpm_ = std::max(idleRpm * 0.72f, rpm_ * (0.76f + 0.12f * clampf(stepFactor, 0.55f, 0.90f)));
                shiftTargetTimer_ = 0.08f;
            } else {
                const float ratioTarget = std::max(idleRpm * 0.85f, std::min(rpm_ * stepFactor, std::max(projectedCoupledRpm, rpm_ * stepFactor)));
                shiftTargetRpm_ = clampf(ratioTarget, idleRpm * 0.85f, safetyMaxRpm * 0.95f);
                shiftTargetTimer_ = 0.12f;
                upshiftDipTimer_ = 0.0f;
            }
            shiftBlendTimer_ = 0.12f;
            lastShiftWasDownshift_ = false;
        }
        clutchLocked_ = false;
        prevGear_ = gear_;
    } else if (gear_ != prevGear_) {
        prevGear_ = gear_;
        clutchLocked_ = false;
        shiftTargetTimer_ = 0.0f;
    }

    if (shiftTargetTimer_ > 0.0f) {
        shiftTargetTimer_ = std::max(0.0f, shiftTargetTimer_ - dt);
    }

    if (shiftBlendTimer_ > 0.0f) {
        shiftBlendTimer_ = std::max(0.0f, shiftBlendTimer_ - dt);
    }

    // Periodic rev limiter: crisp ON/OFF cadence; strictly cut when mechanically over-revving.
    if (!ignitionEnabled) {
        revLimitActive_ = false;
        revLimitGateOpen_ = true;
        prevRevLimitGateOpen_ = true;
        revLimitPhase_ = 0.0f;
    } else if (rpm_ >= redline) {
        revLimitActive_ = true;
    } else if (revLimitActive_ && rpm_ <= redline - 240.0f) {
        revLimitActive_ = false;
        revLimitGateOpen_ = true;
        prevRevLimitGateOpen_ = true;
        revLimitPhase_ = 0.0f;
    }

    const bool mechOverRev = (rpm_ > redline + 120.0f);
    if (overRevPopCooldown_ > 0.0f) overRevPopCooldown_ = std::max(0.0f, overRevPopCooldown_ - dt);
    if (mechOverRev) {
        if (mechOverRevTimer_ <= 0.0f) {
            // Entering downshift/mechanical over-rev: schedule 1-3 spaced residual-fuel pops.
            overRevPopsLeft_ = clampi(localBackfireMaxPops_, 1, 3);
            overRevPopCooldown_ = 0.015f;
        }
        mechOverRevTimer_ += dt;
    } else {
        mechOverRevTimer_ = 0.0f;
        overRevPopsLeft_ = 0;
        overRevPopCooldown_ = 0.0f;
    }

    if (revLimitActive_) {
        prevRevLimitGateOpen_ = revLimitGateOpen_;
        if (mechOverRev) {
            revLimitGateOpen_ = false;
            const bool canInitialPop = (overRevPopsLeft_ > 0 && overRevPopCooldown_ <= 0.0f);
            const bool canSporadicPop = (mechOverRevTimer_ >= 0.32f && overRevPopCooldown_ <= 0.0f &&
                                         smoothedBackfireFreq_ > 0.08f &&
                                         (nextLcg() & 0xFFu) < static_cast<uint32_t>(4 + 14 * smoothedBackfireFreq_));
            if ((canInitialPop || canSporadicPop) &&
                localBackfireEnabled_ && smoothedBackfireIntensity_ > 0.05f &&
                popEnv_ < 0.16f) {
                popBoomPhase_ = 0.0f;
                popEnv_ = 0.50f + 0.42f * smoothedBackfireIntensity_;
                popCrackEnv_ = 0.72f + 0.28f * smoothedBackfireIntensity_;
                popBoomFreqHz_ = 165.0f + 55.0f * smoothedBackfireTone_;
                popHoldTarget_ = static_cast<int>(0.055f * static_cast<float>(sampleRate_));
                popHoldSamples_ = popHoldTarget_;
                backfireUiHoldSamples_ = static_cast<int>(0.145f * static_cast<float>(sampleRate_));
                if (canInitialPop) {
                    --overRevPopsLeft_;
                    overRevPopCooldown_ = 0.085f + 0.035f * static_cast<float>(nextLcg() & 1u);
                } else {
                    overRevPopCooldown_ = 0.16f + 0.12f * static_cast<float>(nextLcg() & 3u) * 0.25f;
                }
            }
        } else {
            revLimitPhase_ += smoothedRevLimitFreqHz_ * dt;
            if (revLimitPhase_ >= 1.0f) revLimitPhase_ -= std::floor(revLimitPhase_);
            // Cleaner 36% duty cycle gives distinct "da-da-da" gaps without overlapping pops.
            revLimitGateOpen_ = (revLimitPhase_ < 0.36f);
        }

        // Only fire a light, short limiter pop when previous pop has mostly decayed (prevents muddy overlap!).
        if (!mechOverRev && prevRevLimitGateOpen_ && !revLimitGateOpen_ && !throttleClosed &&
            localBackfireEnabled_ && smoothedBackfireIntensity_ > 0.08f &&
            popEnv_ < 0.14f) {
            if ((nextLcg() & 3u) < 2u) {  // ~50% of cut cycles for organic rhythm
                popBoomPhase_ = 0.0f;
                popEnv_ = 0.26f + 0.30f * smoothedBackfireIntensity_;
                popCrackEnv_ = 0.45f + 0.38f * smoothedBackfireIntensity_;
                popBoomFreqHz_ = 155.0f + 45.0f * smoothedBackfireTone_;
                popHoldTarget_ = static_cast<int>(0.042f * static_cast<float>(sampleRate_));
                popHoldSamples_ = popHoldTarget_;
                backfireUiHoldSamples_ = static_cast<int>(0.125f * static_cast<float>(sampleRate_));
            }
        }
    } else {
        revLimitGateOpen_ = true;
        prevRevLimitGateOpen_ = true;
    }

    // Engine torque at crank (Nm), scaled by user's revResponse parameter.
    float torque = 0.0f;
    if (ignitionEnabled && (!revLimitActive_ || revLimitGateOpen_)) {
        torque = torqueFactor(rpm_) * 128.0f * effThrottle * revScale;
        if (rpm_ < idleRpm + 180.0f) {
            torque += std::max(0.0f, idleRpm - rpm_) * 0.07f + 4.5f;
        }
    }
    const float friction = 5.5f + 0.0018f * rpm_;
    const bool gearEngaged = (gear_ >= 1 && gear_ <= kNumGears);

    if (!gearEngaged) {
        clutchLocked_ = false;
        const float inertia = 0.065f;
        if (ignitionEnabled) {
            if (throttleClosed && rpm_ > idleRpm + 50.0f) {
                const float decelRpmPerSec = 1600.0f + 3400.0f * smoothedEngineBrake_;
                rpm_ = std::max(idleRpm, rpm_ - decelRpmPerSec * dt);
            } else {
                const float dOmega = (torque - friction) / inertia;
                const float omega = rpm_ * kTwoPi / 60.0f + dOmega * dt;
                rpm_ = omega * 60.0f / kTwoPi;
                if (rpm_ < idleRpm * 0.96f && throttleClosed) {
                    rpm_ = idleRpm * 0.96f;
                }
            }
        } else {
            rpm_ = rpm_ - 3200.0f * dt;
        }
        if (speedMps_ > 0.0f) {
            const float decel = 0.8f + 0.015f * speedMps_ * speedMps_;
            speedMps_ = std::max(0.0f, speedMps_ - decel * dt);
        }
    } else {
        const float ratio = kGearRatios[gear_ - 1] * kFinalDrive;
        const float gearRatioNorm = kGearRatios[gear_ - 1] / kGearRatios[0];
        const float brakeMult = 0.04f + 2.56f * smoothedEngineBrake_;
        const float effectiveClosedFactor = mechOverRev ? 1.0f : (1.0f - effThrottle);

        float force = torque * ratio * kDrivetrainEff / kWheelRadius;
        if (force > 5200.0f) force = 5200.0f;

        if (revLimitActive_ && rpm_ >= redline) {
            force = 0.0f;
        }

        const float drag = 0.14f * speedMps_ * speedMps_;
        const float rolling = speedMps_ > 0.05f ? 32.0f : 0.0f;
        const float engineBrakeForce =
                (speedMps_ > 0.05f)
                        ? (friction * ratio * (0.95f * brakeMult) / kWheelRadius) *
                                  effectiveClosedFactor
                        : 0.0f;

        float accel = (force - (drag + rolling + engineBrakeForce)) / kVehicleMass;

        if ((throttleClosed || mechOverRev) && speedMps_ > 0.05f) {
            const float rpmRatio =
                    clampf((rpm_ - idleRpm) / std::max(redline - idleRpm, 1000.0f), 0.0f, 1.5f);
            float overrunRpmDrop = 0.0f;
            if (smoothedEngineBrake_ > 0.01f) {
                overrunRpmDrop =
                        (2400.0f * smoothedEngineBrake_) * gearRatioNorm * (0.45f + 0.70f * rpmRatio);
            }
            if (mechOverRev) {
                overrunRpmDrop = std::max(overrunRpmDrop, 1500.0f * (0.5f + 0.5f * gearRatioNorm));
            }
            if (overrunRpmDrop > 0.0f) {
                const float overrunSpeedDrop =
                        (overrunRpmDrop / 60.0f) * (kTwoPi * kWheelRadius) / ratio;
                accel = std::min(accel, -overrunSpeedDrop);
            }
        }

        speedMps_ = std::max(0.0f, speedMps_ + accel * dt);

        const float wheelRpm = (speedMps_ / (kTwoPi * kWheelRadius)) * 60.0f;
        const float coupledRpm = wheelRpm * ratio;

        if (!ignitionEnabled) {
            clutchLocked_ = false;
            rpm_ = rpm_ - 3200.0f * dt;
        } else if (shiftTargetTimer_ > 0.0f) {
            // Unified smooth clutch-engagement ramp for BOTH upshift and downshift:
            // whips rapidly (~22/s => ~90-130 ms sweep) with zero single-frame teleport.
            const float rampRate = lastShiftWasDownshift_ ? 22.0f : 20.0f;
            rpm_ += (shiftTargetRpm_ - rpm_) * std::min(1.0f, rampRate * dt);
            if (lastShiftWasDownshift_ && rpm_ >= redline) revLimitActive_ = true;
            if (std::fabs(shiftTargetRpm_ - rpm_) < 45.0f) {
                shiftTargetTimer_ = 0.0f;
            }
        } else if (upshiftDipTimer_ > 0.0f && throttleClosed && ignitionEnabled) {
            upshiftDipTimer_ = std::max(0.0f, upshiftDipTimer_ - dt);
            if (rpm_ < upshiftRecoveryTarget_) {
                rpm_ = std::min(upshiftRecoveryTarget_, rpm_ + upshiftRecoveryRate_ * dt);
            }
        } else if (throttleClosed && rpm_ > idleRpm + 80.0f) {
            if (rpm_ > coupledRpm + 60.0f) {
                const float dropPerSec =
                        (900.0f + 2600.0f * smoothedEngineBrake_) * (0.6f + 0.4f * gearRatioNorm);
                rpm_ = std::max(idleRpm, std::max(coupledRpm, rpm_ - dropPerSec * dt));
            } else {
                const float target = std::max(idleRpm, coupledRpm);
                rpm_ += (target - rpm_) * std::min(1.0f, 20.0f * dt);
            }
            if (coupledRpm < idleRpm) clutchLocked_ = false;
        } else {
            if (coupledRpm < idleRpm * 0.94f && effThrottle < 0.05f) {
                clutchLocked_ = false;
            }
            if (!clutchLocked_ && shiftBlendTimer_ <= 0.0f &&
                coupledRpm >= std::max(idleRpm, rpm_ - 120.0f)) {
                clutchLocked_ = true;
            }

            if (clutchLocked_) {
                rpm_ += (coupledRpm - rpm_) * std::min(1.0f, 24.0f * dt);
            } else if (coupledRpm > rpm_ + 40.0f && shiftBlendTimer_ > 0.0f) {
                rpm_ += (coupledRpm - rpm_) * std::min(1.0f, 26.0f * dt);
                if (coupledRpm - rpm_ < 60.0f) clutchLocked_ = true;
            } else {
                // Strongly gear-dependent reflected inertia & load: 1st gear revs fast & snappy,
                // 6th gear feels distinctly heavy and sluggish when pulling from low RPM.
                const float gIdx = static_cast<float>(gear_ - 1);
                const float slipInertia = 0.062f + 0.024f * gIdx + 0.0032f * gIdx * gIdx;
                const float gearLoadDrag = (12.0f * gIdx) * (0.35f + 0.65f * clampf(rpm_ / std::max(redline, 1000.0f), 0.0f, 1.0f));
                const float clutchDrag = clampf((rpm_ - coupledRpm) * 0.012f, 0.0f, 55.0f) *
                                         (0.18f * (1.0f - effThrottle));
                const float netTorque = torque - friction * 0.65f - clutchDrag - gearLoadDrag;
                float dRpm = (netTorque / slipInertia) * (60.0f / kTwoPi) * dt;

                const float maxNaturalDropPerSec =
                        (750.0f + 2200.0f * smoothedEngineBrake_) * (0.55f + 0.45f * gearRatioNorm);
                if (dRpm < -maxNaturalDropPerSec * dt && rpm_ > coupledRpm + 80.0f) {
                    dRpm = -maxNaturalDropPerSec * dt;
                }

                float nextRpm = rpm_ + dRpm;

                if (shiftBlendTimer_ > 0.0f && (!lastShiftWasDownshift_ || coupledRpm > nextRpm)) {
                    nextRpm += (coupledRpm - nextRpm) * std::min(1.0f, 18.0f * dt);
                }

                if (nextRpm < coupledRpm) nextRpm = coupledRpm;
                if (nextRpm < idleRpm) nextRpm = idleRpm;
                rpm_ = nextRpm;
            }
        }
    }

    rpm_ = clampf(rpm_, 0.0f, safetyMaxRpm);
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

    throttleTarget_ = clampf(ctlThrottle_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    masterGainTarget_ = clampf(ctlMasterGain_.load(std::memory_order_relaxed), 0.0f, 1.0f);

    const float sr = static_cast<float>(sampleRate_);
    const float dt = 1.0f / sr;
    constexpr float cycleDeg = 720.0f;
    const int32_t channels = channelCount_;

    for (int32_t frame = 0; frame < numFrames; ++frame) {
        // ---- Per-sample parameter smoothing ----
        smoothedThrottle_ += throttleSmoothCoef_ * (throttleTarget_ - smoothedThrottle_);
        smoothedGain_ += gainSmoothCoef_ * (masterGainTarget_ - smoothedGain_);
        smoothedRevResponse_ +=
                paramSmoothCoef_ * (localRevResponse_ - smoothedRevResponse_);
        smoothedEngineBrake_ +=
                paramSmoothCoef_ * (localEngineBrakeIntensity_ - smoothedEngineBrake_);
        smoothedRevLimitFreqHz_ +=
                paramSmoothCoef_ * (localRevLimitFreqHz_ - smoothedRevLimitFreqHz_);
        smoothedCombustionCrispness_ +=
                paramSmoothCoef_ * (localCombustionCrispness_ - smoothedCombustionCrispness_);
        smoothedExhaustFlow_ += paramSmoothCoef_ * (localExhaustFlow_ - smoothedExhaustFlow_);
        smoothedToneThickness_ +=
                paramSmoothCoef_ * (localToneThickness_ - smoothedToneThickness_);
        smoothedHighRpmHowl_ +=
                paramSmoothCoef_ * (localHighRpmHowl_ - smoothedHighRpmHowl_);
        smoothedIntakeRoar_ += paramSmoothCoef_ * (localIntakeRoar_ - smoothedIntakeRoar_);
        smoothedExhaustBass_ += paramSmoothCoef_ * (localExhaustBass_ - smoothedExhaustBass_);
        smoothedBackfireFreq_ +=
                paramSmoothCoef_ * (localBackfireFrequency_ - smoothedBackfireFreq_);
        smoothedBackfireIntensity_ +=
                paramSmoothCoef_ * (localBackfireIntensity_ - smoothedBackfireIntensity_);
        smoothedBackfireTone_ += paramSmoothCoef_ * (localBackfireTone_ - smoothedBackfireTone_);

        // Crisp auto downshift blip envelope (fast 18% attack, smooth 82% release).
        float autoBlipEnv = 0.0f;
        if (autoBlipTimer_ > 0.0f) {
            const float norm = 1.0f - (autoBlipTimer_ / std::max(autoBlipDuration_, 0.001f));
            const float shaped = (norm < 0.18f)
                                         ? (norm / 0.18f)
                                         : (1.0f - (norm - 0.18f) / 0.82f);
            autoBlipEnv = autoBlipPeak_ * clampf(shaped, 0.0f, 1.0f);
            autoBlipTimer_ = std::max(0.0f, autoBlipTimer_ - dt);
        }

        const float effThrottle = clampf(std::max(smoothedThrottle_, autoBlipEnv), 0.0f, 1.0f);
        const float rpmNorm = clampf(rpm_ / 18000.0f, 0.0f, 1.15f);
        const float rpmNormClamped = clampf(rpmNorm, 0.0f, 1.0f);

        // ---- Control-rate physics & filter coefficient updates (every 16 samples) ----
        if (controlCounter_ <= 0) {
            controlCounter_ = kControlTickSamples;
            const bool ignitionEnabled =
                    localCfgIgnition_ && ctlIgnitionEnabled_.load(std::memory_order_relaxed);
            gear_ = clampi(ctlGear_.load(std::memory_order_relaxed), 0, kNumGears);
            updatePhysics(effThrottle, ignitionEnabled);

            exhaust_.setParams(localExhaustFreqHz_, localExhaustResonance_,
                               localExhaustOpenness_, localCylinders_,
                               smoothedHighRpmHowl_, smoothedExhaustBass_, rpmNormClamped);

            // Wide master LP controlled directly by "尾段出口（明暗厚薄）" so sliding 0->100% is unmistakable.
            const float lpHz = 420.0f * std::pow(10000.0f / 420.0f,
                                                 clampf(smoothedToneThickness_, 0.0f, 1.0f));
            masterLpCoef_ = onePoleLpCoef(lpHz, sr);
            masterMakeupGain_ = 1.85f;

            // Backfire tone LP cutoff (420 Hz deep boom .. 1800 Hz sharp rifle crack).
            const float popLpHz = 420.0f * std::pow(1800.0f / 420.0f, smoothedBackfireTone_);
            popLpCoef_ = onePoleLpCoef(popLpHz, sr);

            // Overrun backfire triggering (completely silent when backfireEnabled is false).
            if (!localBackfireEnabled_ || smoothedBackfireIntensity_ <= 0.001f ||
                smoothedBackfireFreq_ <= 0.001f) {
                if (!localBackfireEnabled_) {
                    multiPopCount_ = 0;
                    popEnv_ = 0.0f;
                    popCrackEnv_ = 0.0f;
                    popHoldSamples_ = 0;
                    backfireUiHoldSamples_ = 0;
                }
            } else if (ignitionEnabled && !revLimitActive_ && effThrottle < 0.08f &&
                       rpm_ > 3000.0f && popEnv_ < 0.12f) {
                const float prob = 0.0006f + 0.0080f * smoothedBackfireFreq_;
                const uint32_t r = nextLcg();
                if ((r & 0xFFFFu) < static_cast<uint32_t>(prob * 65536.0f)) {
                    const float intensity = smoothedBackfireIntensity_;
                    popBoomPhase_ = 0.0f;
                    popEnv_ = 0.48f + 0.48f * intensity;
                    popCrackEnv_ = 0.55f + 0.45f * intensity;
                    popBoomFreqHz_ = 125.0f + 55.0f * smoothedBackfireTone_;
                    popHoldTarget_ = static_cast<int>(0.075f * sr);
                    popHoldSamples_ = popHoldTarget_;
                    backfireUiHoldSamples_ = static_cast<int>(0.145f * sr);
                    const int maxPops = clampi(localBackfireMaxPops_, 1, 5);
                    if (maxPops > 1) {
                        const uint32_t roll = nextLcg() & 15u;
                        const uint32_t thresh =
                                static_cast<uint32_t>(4.0f + smoothedBackfireFreq_ * 10.0f);
                        if (roll < thresh) {
                            const int extra =
                                    1 + static_cast<int>(nextLcg() %
                                                         static_cast<uint32_t>(maxPops - 1));
                            multiPopCount_ = extra;
                            multiPopDelay_ = static_cast<int>(
                                    (0.048f + 0.025f * static_cast<float>(nextLcg() & 3u)) * sr);
                        }
                    }
                }
            }

            telemRpm_.store(rpm_, std::memory_order_relaxed);
            telemLoad_.store(effThrottle, std::memory_order_relaxed);
            telemGear_.store(gear_, std::memory_order_relaxed);
            telemRevLimit_.store(revLimitActive_ ? 1 : 0, std::memory_order_relaxed);
            telemBackfire_.store(
                    (localBackfireEnabled_ && smoothedBackfireIntensity_ > 0.001f &&
                     (backfireUiHoldSamples_ > 0 || popHoldSamples_ > 0 || popEnv_ > 0.08f))
                            ? 1
                            : 0,
                    std::memory_order_relaxed);
        }
        --controlCounter_;

        const bool ignitionEnabled =
                localCfgIgnition_ && ctlIgnitionEnabled_.load(std::memory_order_relaxed);
        const bool sparkAllowed = ignitionEnabled && (!revLimitActive_ || revLimitGateOpen_);

        // Smooth spark gate & ignition on/off envelopes to eliminate digital clicks.
        // Never mute the engine during mechanical over-rev: pistons are still pumping loudly!
        const bool isOverRevAudio = ignitionEnabled && (rpm_ > localRedlineRpm_ + 100.0f);
        const float gateTarget = sparkAllowed ? 1.0f : (isOverRevAudio ? 0.68f : 0.0f);
        sparkGateSmooth_ += sparkGateSmoothCoef_ * (gateTarget - sparkGateSmooth_);
        const float ignTarget = (ignitionEnabled && rpm_ > 30.0f) ? 1.0f : 0.0f;
        ignitionMix_ += ignitionMixCoef_ * (ignTarget - ignitionMix_);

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

        const float cylinders = static_cast<float>(localCylinders_);
        const float firingFreq = std::max((rpm_ / 60.0f) * cylinders * 0.5f, 4.0f);
        const float firingInterval = 1.0f / firingFreq;

        // Trigger bipolar combustion pressure impulse + physical body thump + ignition crack.
        if (fired > 0.0f && (sparkAllowed || isOverRevAudio)) {
            const float f = std::min(fired, 2.0f);
            const float ampJitter = 0.90f + 0.20f * (static_cast<float>(nextLcg() & 0xFFu) / 255.0f);
            pulseJitterDecay_ = 0.92f + 0.16f * (static_cast<float>(nextLcg() & 0xFFu) / 255.0f);
            lastPulseAmp_ = ampJitter;

            ignitionFast_ = std::min(ignitionFast_ + 0.85f * f * ampJitter, 1.75f);
            ignitionSlow_ = std::min(ignitionSlow_ + 0.45f * f * ampJitter, 1.15f);

            if (thumpEnv_ < 0.08f) {
                thumpPhase_ = 0.0f;
            }
            thumpEnv_ = std::min(thumpEnv_ + 0.80f * f * ampJitter, 1.25f);
            thumpFreqHz_ = (localCylinders_ == 1)
                                   ? (78.0f + 95.0f * rpmNormClamped)
                                   : (95.0f + 160.0f * rpmNormClamped);

            crackEnv_ = std::min(crackEnv_ + 0.95f * f * ampJitter, 1.60f);
            flowPulseEnv_ = std::min(flowPulseEnv_ + 0.90f * f, 1.25f);
        }

        const float widthScale = (localCylinders_ == 1) ? 0.15f :
                                 (localCylinders_ == 2) ? 0.18f : 0.22f;
        const float fastTau = clampf(firingInterval * widthScale * pulseJitterDecay_, 0.00032f, 0.0045f);
        const float slowTau = clampf(fastTau * 2.4f, 0.00078f, 0.0110f);
        ignitionFast_ *= std::exp(-dt / fastTau);
        ignitionSlow_ *= std::exp(-dt / slowTau);

        const float rawBipolar = ignitionFast_ - ignitionSlow_;
        ignitionSmooth_ += ignitionAttackCoef_ * (rawBipolar - ignitionSmooth_);

        // Physical body thump oscillator.
        const float thumpTau = clampf(firingInterval * (localCylinders_ == 1 ? 0.24f : 0.34f),
                                      0.0008f, 0.0095f);
        thumpEnv_ *= std::exp(-dt / thumpTau);
        thumpPhase_ += thumpFreqHz_ * dt;
        if (thumpPhase_ >= 1.0f) thumpPhase_ -= std::floor(thumpPhase_);
        const float tp = kTwoPi * thumpPhase_;
        const float thumpWave = (0.58f * std::sin(tp) +
                                 0.30f * std::sin(2.0f * tp) +
                                 0.14f * std::sin(3.0f * tp) +
                                 0.07f * std::sin(4.0f * tp)) *
                                thumpEnv_;

        // Combustion crack bandpass: wide 0 -> 2.1 scaling so "燃燒室／火星塞" is unmistakably audible!
        crackEnv_ *= crackDecay_;
        const float crackRaw = nextNoise();
        crackHpState_ = crackHpCoef_ * (crackHpState_ + crackRaw - crackHpPrevIn_);
        crackHpPrevIn_ = crackRaw;
        crackLpState_ += crackLpCoef_ * (crackHpState_ - crackLpState_);
        if (!(crackLpState_ == crackLpState_)) crackLpState_ = 0.0f;
        const float crackSig = crackLpState_ * crackEnv_ * (2.10f * smoothedCombustionCrispness_);

        // Pulse-modulated exhaust gas flow noise: wide 0 -> 1.0 scaling for "排氣中段（排氣氣流）".
        const float flowTau = clampf(firingInterval * 0.42f, 0.0012f, 0.018f);
        flowPulseEnv_ *= std::exp(-dt / flowTau);
        const float flowRaw = nextNoise();
        flowHpState_ = flowHpCoef_ * (flowHpState_ + flowRaw - flowHpPrevIn_);
        flowHpPrevIn_ = flowRaw;
        flowLpState_ += flowLpCoef_ * (flowHpState_ - flowLpState_);
        if (!(flowLpState_ == flowLpState_)) flowLpState_ = 0.0f;
        const float flowFloor = (localCylinders_ <= 2) ? 0.05f : 0.16f;
        const float overRevPumpBoost = isOverRevAudio ? 0.45f : 0.0f;
        const float flowAmp = (smoothedExhaustFlow_ * (0.28f + 0.68f * effThrottle) + overRevPumpBoost) *
                              (flowFloor + (1.0f - flowFloor) * flowPulseEnv_) *
                              sparkGateSmooth_;
        const float flowSig = flowLpState_ * flowAmp;

        // Throttle-dependent airbox intake roar: wide 0 -> 1.5 scaling for "空濾盒／集氣箱（進氣吼聲）".
        const float intakeRaw = nextNoise();
        intakeHpState_ = intakeHpCoef_ * (intakeHpState_ + intakeRaw - intakeHpPrevIn_);
        intakeHpPrevIn_ = intakeRaw;
        intakeLpState_ += intakeLpCoef_ * (intakeHpState_ - intakeLpState_);
        if (!(intakeLpState_ == intakeLpState_)) intakeLpState_ = 0.0f;
        const float intakeAmp =
                smoothedIntakeRoar_ * (effThrottle * effThrottle * 0.95f + effThrottle * 0.25f) *
                (0.25f + 0.75f * flowPulseEnv_) * (0.35f + 0.65f * rpmNormClamped) *
                sparkGateSmooth_;
        const float intakeSig = intakeLpState_ * intakeAmp;

        // Per-cylinder harmonic continuity.
        float contScale = 1.0f;
        if (localCylinders_ == 1) contScale = 0.0f;
        else if (localCylinders_ == 2) contScale = 0.16f;
        else if (localCylinders_ == 3) contScale = 0.42f;
        else if (localCylinders_ == 4) contScale = 0.72f;
        else if (localCylinders_ == 5) contScale = 0.85f;

        firingPhase_ += firingFreq * dt;
        if (firingPhase_ >= 1.0f) {
            firingPhase_ -= std::floor(firingPhase_);
            fireIndex_ = (fireIndex_ + 1) % std::max(1, localCylinders_);
        }
        // Lookup 256-sample asymmetric combustion pressure pulse wavetable (linear interpolation).
        const float tblPos = firingPhase_ * static_cast<float>(kCombustionTableSize);
        const int tblIdx0 = static_cast<int>(tblPos) & (kCombustionTableSize - 1);
        const int tblIdx1 = (tblIdx0 + 1) & (kCombustionTableSize - 1);
        const float tblFrac = tblPos - std::floor(tblPos);
        const float cylScale = cylAsym_[fireIndex_ & 7];
        const float pressurePulse =
                (combustionTable_[tblIdx0] + (combustionTable_[tblIdx1] - combustionTable_[tblIdx0]) * tblFrac) *
                cylScale;
        // 12-harmonic Nyquist-safe sportbike spectrum:
        // Heavy 1st..6th harmonics deliver thick meaty body; 7th..12th scale with highRpmHowl & RPM.
        // Smooth fade-out before 0.42 * sampleRate prevents high-RPM aliasing fizz.
        const float hBoost = 0.18f + 0.82f * smoothedHighRpmHowl_ * rpmNormClamped;
        const float nyqLimit = 0.42f * sr;
        static constexpr float kBaseWeights[12] = {
            0.34f, 0.24f, 0.16f, 0.12f, 0.085f, 0.062f,
            0.045f, 0.034f, 0.025f, 0.019f, 0.014f, 0.010f
        };
        float firingWave = 0.0f;
        const float p = kTwoPi * firingPhase_;
        for (int h = 1; h <= 12; ++h) {
            const float hFreq = firingFreq * static_cast<float>(h);
            if (hFreq >= nyqLimit) break;
            const float nyqFade = clampf((nyqLimit - hFreq) / (0.08f * sr), 0.0f, 1.0f);
            const float w = (h <= 6) ? kBaseWeights[h - 1] : (kBaseWeights[h - 1] * hBoost);
            firingWave += w * nyqFade * std::sin(p * static_cast<float>(h));
        }

        const float crankFreq = rpm_ / 60.0f;
        crankSinePhase_ += crankFreq * dt;
        if (crankSinePhase_ >= 1.0f) crankSinePhase_ -= std::floor(crankSinePhase_);
        const float crankSine = std::sin(kTwoPi * crankSinePhase_);

        subOctavePhase_ += (crankFreq * 0.5f) * dt;
        if (subOctavePhase_ >= 1.0f) subOctavePhase_ -= std::floor(subOctavePhase_);
        const float subSine = std::sin(kTwoPi * subOctavePhase_);

        const float loadScale = 0.48f + 0.52f * effThrottle;
        const float driveGain = 1.10f + 0.75f * effThrottle;
        const float rpmGain = 0.70f + 0.38f * rpmNormClamped;

        float excitation = 0.0f;
        if (ignitionMix_ > 0.0005f) {
            const float pulseDrive = fastTanh(ignitionSmooth_ * driveGain) * 0.78f;
            const float thumpAmt = (localCylinders_ == 1) ? 0.72f :
                                   (localCylinders_ == 2) ? 0.55f : 0.34f;
            const float bodyPunch = thumpWave * thumpAmt;

            const float bedAmp =
                    ((0.26f + 0.32f * rpmNormClamped) * sparkGateSmooth_) * contScale;
            const float harmonicBody = (pressurePulse * 0.44f +
                                        firingWave * 0.42f +
                                        crankSine * (0.24f + 0.10f * effThrottle) +
                                        subSine * 0.16f) *
                                       bedAmp;

            excitation = ((pulseDrive + bodyPunch + crackSig * 0.58f + harmonicBody) *
                                  loadScale * rpmGain +
                          flowSig * 1.35f +
                          intakeSig * 1.55f) *
                         ignitionMix_;
        }

        // First DC blocker strictly removes any residual offset before comb filtering.
        const float cleanExcitation = preExhaustDc_.process(excitation);

        // Exhaust valve opening envelope (Farnell-style 4-stroke cycle: peaks during exhaust quadrant).
        const float cycleNorm = static_cast<float>(crankAngle_ / (kTwoPi * 2.0));
        const float cycleFrac = cycleNorm - std::floor(cycleNorm);
        const float valveOpen = (cycleFrac > 0.72f)
                                        ? std::sin(((cycleFrac - 0.72f) / 0.28f) * 3.14159265f)
                                        : 0.0f;

        // AM-modulated mid-high combustion turbulence noise (breaks sterile synth tone).
        const float turbRaw = nextNoise() * (0.35f + 0.65f * flowPulseEnv_) * (0.40f + 0.60f * effThrottle);
        turbLpState_ += 0.22f * (turbRaw - turbLpState_);
        if (!(turbLpState_ == turbLpState_)) turbLpState_ = 0.0f;
        const float amCombustNoise = turbLpState_ * (0.14f + 0.16f * smoothedCombustionCrispness_) * ignitionMix_;

        // Engine-block structural vibration bypass (~210 Hz LP of piston/combustion thump; bypasses sharp pipe).
        const float blockCoef = onePoleLpCoef(210.0f, sr);
        blockLpState_ += blockCoef * ((pressurePulse * 0.55f + crankSine * 0.45f) - blockLpState_);
        if (!(blockLpState_ == blockLpState_)) blockLpState_ = 0.0f;
        const float blockRumble = blockLpState_ * (0.18f + 0.14f * smoothedExhaustBass_) * loadScale * ignitionMix_;

        // ---- Exhaust DSP (4-tube coupled waveguide modulated by exhaust valve) ----
        const float wet = exhaust_.process(cleanExcitation + amCombustNoise, valveOpen);
        const float openScale = 0.55f + 0.55f * (exhaust_.wetMix() > 0.0f ? localExhaustOpenness_ : 0.0f);
        // Duck main roar slightly (~25%) during a backfire pop so the crack cuts cleanly through.
        const float popDuck = 1.0f - 0.26f * clampf(popEnv_, 0.0f, 1.0f);
        float preMaster = ((wet * exhaust_.wetMix() + cleanExcitation * exhaust_.dryMix()) * openScale +
                           blockRumble) * popDuck;

        // ---- Backfire / overrun pops (clean, punchy, bypasses comb filter) ----
        if (popHoldSamples_ > 0) --popHoldSamples_;
        if (backfireUiHoldSamples_ > 0) --backfireUiHoldSamples_;
        if (multiPopCount_ > 0 && localBackfireEnabled_ && !revLimitActive_) {
            if (--multiPopDelay_ <= 0) {
                popBoomPhase_ = 0.0f;
                popEnv_ = 0.45f + 0.42f * smoothedBackfireIntensity_;
                popCrackEnv_ = 0.55f + 0.42f * smoothedBackfireIntensity_;
                popBoomFreqHz_ = 125.0f + 55.0f * smoothedBackfireTone_;
                popHoldSamples_ = popHoldTarget_;
                backfireUiHoldSamples_ = static_cast<int>(0.145f * sr);
                --multiPopCount_;
                multiPopDelay_ = static_cast<int>(0.052f * sr);
            }
        }
        float rawPopSignal = 0.0f;
        if (localBackfireEnabled_ && smoothedBackfireIntensity_ > 0.001f &&
            (popEnv_ > 0.001f || popCrackEnv_ > 0.001f) && ignitionMix_ > 0.0005f) {
            popBoomFreqHz_ += (88.0f - popBoomFreqHz_) * (dt * 34.0f);
            popBoomPhase_ += popBoomFreqHz_ * dt;
            if (popBoomPhase_ >= 1.0f) popBoomPhase_ -= std::floor(popBoomPhase_);
            const float boomWave = std::sin(kTwoPi * popBoomPhase_) * popEnv_;

            const float popNoise = nextNoise();
            popLpState1_ += popLpCoef_ * (popNoise - popLpState1_);
            if (!(popLpState1_ == popLpState1_)) popLpState1_ = 0.0f;
            popLpState2_ += popLpCoef_ * (popLpState1_ - popLpState2_);
            if (!(popLpState2_ == popLpState2_)) popLpState2_ = 0.0f;
            const float crackBurst = popLpState2_ * popCrackEnv_ * 1.45f;

            popSmooth_ += 0.28f * (std::min(popEnv_, 1.0f) - popSmooth_);
            const float popGain = 0.20f + 0.72f * smoothedBackfireIntensity_;
            rawPopSignal =
                    fastTanh((boomWave * 0.85f + crackBurst) * 1.15f) * popGain * ignitionMix_;
        } else {
            popSmooth_ *= popEnvDecay_;
        }
        popSigSmooth_ += popSigSmoothCoef_ * (rawPopSignal - popSigSmooth_);
        preMaster += popSigSmooth_;
        popEnv_ *= popEnvDecay_;
        popCrackEnv_ *= popCrackDecay_;

        // ---- Master LP + DC blocker + clean soft clip ----
        masterLpState_ += masterLpCoef_ * (preMaster - masterLpState_);
        if (!(masterLpState_ == masterLpState_)) masterLpState_ = 0.0f;

        const float dcBlocked = masterDc_.process(masterLpState_);
        const float mixed = fastTanh(dcBlocked * masterMakeupGain_);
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
