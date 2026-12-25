#include "EngineSynth.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;
constexpr float kCycleDeg = 720.0f;
constexpr float kGearRatios[6] = {3.40f, 2.38f, 1.74f, 1.32f, 1.02f, 0.80f};
constexpr float kFinalDrive = 7.8f;
constexpr float kWheelRadius = 0.315f;
constexpr float kVehicleMass = 280.0f;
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

inline float wrap720(float deg) noexcept {
    float d = std::fmod(deg, kCycleDeg);
    if (d < 0.0f) d += kCycleDeg;
    return d;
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
    preExhaustDc_.prepare(28.0f, sr);
    masterDc_.prepare(26.0f, sr);
    masterEarTilt_.reset();
    masterEarTiltDb_ = -3.8f;
    masterEarTilt_.setHighShelf(1200.0f, masterEarTiltDb_, 0.70f, sr);

    throttleSmoothCoef_ = clampf(1.0f - std::exp(-1.0f / (0.020f * sr)), 0.0f, 1.0f);
    gainSmoothCoef_ = clampf(1.0f - std::exp(-1.0f / (0.020f * sr)), 0.0f, 1.0f);
    paramSmoothCoef_ = clampf(1.0f - std::exp(-1.0f / (0.018f * sr)), 0.0f, 1.0f);

    sparkGateSmoothCoef_ = clampf(1.0f - std::exp(-1.0f / (0.0025f * sr)), 0.005f, 1.0f);
    combustMixCoef_ = clampf(1.0f - std::exp(-1.0f / (0.0220f * sr)), 0.001f, 1.0f);
    motoringMixCoef_ = clampf(1.0f - std::exp(-1.0f / (0.0250f * sr)), 0.001f, 1.0f);
    popSigSmoothCoef_ = clampf(1.0f - std::exp(-1.0f / (0.0020f * sr)), 0.01f, 1.0f);
    ignitionAttackCoef_ = clampf(1.0f - std::exp(-1.0f / (0.00018f * sr)), 0.05f, 1.0f);

    crackHpCoef_ = onePoleHpAlpha(140.0f, sr);
    crackLpCoef_ = onePoleLpCoef(1550.0f, sr);
    flowHpCoef_ = onePoleHpAlpha(180.0f, sr);
    flowLpCoef_ = onePoleLpCoef(1800.0f, sr);
    intakeHpCoef_ = onePoleHpAlpha(220.0f, sr);
    intakeLpCoef_ = onePoleLpCoef(2400.0f, sr);
    clunkEnvDecay_ = std::exp(-1.0f / (0.036f * sr));
    clunkNoiseDecay_ = std::exp(-1.0f / (0.012f * sr));
    clunkHpCoef_ = onePoleHpAlpha(420.0f, sr);
    clunkLpCoef_ = onePoleLpCoef(1400.0f, sr);

    blockLpCoef_ = onePoleLpCoef(215.0f, sr);
    motoringLpCoef_ = onePoleLpCoef(780.0f, sr);

    popEnvDecay_ = std::exp(-1.0f / (0.024f * sr));
    popCrackDecay_ = std::exp(-1.0f / (0.0055f * sr));

    // Overrun / lift-off acoustic time constants (smooth DFCO entry & gentle recovery near idle).
    dfcoAttackCoef_ = clampf(1.0f - std::exp(-1.0f / (0.090f * sr)), 0.0001f, 1.0f);
    dfcoReleaseCoef_ = clampf(1.0f - std::exp(-1.0f / (0.140f * sr)), 0.0001f, 1.0f);
    liftThudDecay_ = std::exp(-1.0f / (0.038f * sr));
    liftThudPuffDecay_ = std::exp(-1.0f / (0.022f * sr));
    liftLoadMemoryDecay_ = std::exp(-1.0f / (0.42f * sr));
    liftPuffHpCoef_ = onePoleHpAlpha(110.0f, sr);
    liftPuffLpCoef_ = onePoleLpCoef(440.0f, sr);
    vacHpCoef_ = onePoleHpAlpha(120.0f, sr);
    vacLpCoef_ = onePoleLpCoef(420.0f, sr);
    vacPulseSmoothCoef_ = clampf(1.0f - std::exp(-kTwoPi * 16.0f / sr), 0.0001f, 1.0f);

    localIdleRpm_ = clampf(cfgIdleRpm_.load(std::memory_order_relaxed), 900.0f, 2500.0f);
    localDefaultGear_ = clampi(cfgDefaultGear_.load(std::memory_order_relaxed), 0, kNumGears);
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
    combustMix_ = 1.0f;
    motoringMix_ = 1.0f;
    popSigSmooth_ = 0.0f;
    masterMakeupGain_ = 1.55f;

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
    clutchCutTimer_ = 0.0f;
    clutchCutDuration_ = 0.050f;
    shiftDipGain_ = 1.0f;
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
    motoringLpState_ = 0.0f;
    turbLpState_ = 0.0f;
    controlCounter_ = 0;

    crankAngle_ = 0.0;
    for (int i = 0; i < kMaxCylinders; ++i) cylJitter_[i] = 1.0f;

    ignitionFast_ = 0.0f;
    ignitionSlow_ = 0.0f;
    ignitionSmooth_ = 0.0f;
    pulseJitterDecay_ = 1.0f;

    thumpPhase_ = 0.0f;
    thumpEnv_ = 0.0f;
    thumpFreqHz_ = 110.0f;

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
    intakeHelmholtz_.reset();
    intakeFormant_.reset();
    intakeThrottlePrev_ = -1.0f;
    intakeRpmPrev_ = -1.0f;

    // 256-sample asymmetric combustion pressure pulse (sharp rise, smooth blowdown tail).
    {
        double sum = 0.0;
        for (int i = 0; i < kCombustionTableSize; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(kCombustionTableSize);
            const float rise = 1.0f - std::exp(-t * 20.0f);
            const float decay = std::exp(-t * 4.8f);
            const float window = std::sin(kPi * t);
            const float val = rise * decay * (0.65f + 0.35f * window) *
                              (1.0f + 0.28f * std::sin(kTwoPi * t * 2.0f));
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

    dfcoActive_ = false;
    dfcoDelayTimer_ = 0.0f;
    dfcoMix_ = 0.0f;
    prevRenderThrottle_ = 0.0f;
    liftLoadMemory_ = 0.0f;
    liftOffLatched_ = false;
    liftThudEnv_ = 0.0f;
    liftThudPhase_ = 0.0f;
    liftThudFreqHz_ = 86.0f;
    liftThudCooldown_ = 0.0f;
    liftThudPuffEnv_ = 0.0f;
    liftPuffHpPrevIn_ = 0.0f;
    liftPuffHpState_ = 0.0f;
    liftPuffLpState_ = 0.0f;
    vacHpPrevIn_ = 0.0f;
    vacHpState_ = 0.0f;
    vacLpState_ = 0.0f;
    vacLp2State_ = 0.0f;
    vacPulseSmooth_ = 0.0f;
    canisterPhase_ = 0.0f;
    canisterEnv_ = 0.0f;
    canisterFreqHz_ = 112.0f;
    canisterGritLp_ = 0.0f;
    canisterPunchPhase_ = 0.0f;
    canisterPunchEnv_ = 0.0f;
    canisterPunchFreqHz_ = 240.0f;
    clunkEnv_ = 0.0f;
    clunkPhase_ = 0.0f;
    clunkFreqHz_ = 155.0f;
    clunkNoiseEnv_ = 0.0f;
    clunkHpPrevIn_ = 0.0f;
    clunkHpState_ = 0.0f;
    clunkLpState_ = 0.0f;
    clunkGain_ = 1.0f;

    lcgState_ = 0x12345678u;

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

float EngineSynth::lookupCombustion(float normPhase) const noexcept {
    const float clamped = clampf(normPhase, 0.0f, 0.9999f);
    const float pos = clamped * static_cast<float>(kCombustionTableSize - 1);
    const int i0 = static_cast<int>(pos);
    const int i1 = std::min(i0 + 1, kCombustionTableSize - 1);
    const float frac = pos - static_cast<float>(i0);
    return combustionTable_[i0] + (combustionTable_[i1] - combustionTable_[i0]) * frac;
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
                                  ? wrap720(cfgIgnitionAngles_[i].load(std::memory_order_relaxed))
                                  : 0.0f;
    }
    localDefaultGear_ = clampi(cfgDefaultGear_.load(std::memory_order_relaxed), 0, kNumGears);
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
    const float safetyMaxRpm = std::min(30000.0f, std::max(redline * 1.65f, 26000.0f));
    const bool throttleClosed = (effThrottle < 0.04f);
    // DFCO (deceleration fuel cut-off) with hysteresis: cut fuel above fast-idle,
    // restore before idle so the engine does not stumble and auto-blips stay audible.
    if (!dfcoActive_) {
        if (ignitionEnabled && effThrottle < 0.04f && rpm_ > idleRpm + 620.0f) {
            dfcoDelayTimer_ += dt;
            if (dfcoDelayTimer_ >= 0.18f) {
                dfcoActive_ = true;
            }
        } else {
            dfcoDelayTimer_ = 0.0f;
        }
    } else if (!ignitionEnabled || effThrottle > 0.07f || rpm_ <= idleRpm + 320.0f) {
        dfcoActive_ = false;
        dfcoDelayTimer_ = 0.0f;
    }
    const float revScale = 0.25f + 1.05f * smoothedRevResponse_;

    if (gear_ != prevGear_ && prevGear_ >= 1 && gear_ >= 1) {
        const float wheelRpm = (speedMps_ / (kTwoPi * kWheelRadius)) * 60.0f;
        const float oldRatio = kGearRatios[prevGear_ - 1] * kFinalDrive;
        const float newRatio = kGearRatios[gear_ - 1] * kFinalDrive;
        const float stepFactor = newRatio / std::max(oldRatio, 0.1f);
        const float projectedCoupledRpm = wheelRpm * newRatio;
        const bool isDownshift = (gear_ < prevGear_);

        if (isDownshift) {
            const float ratioTarget = std::max(projectedCoupledRpm, rpm_ * stepFactor);
            shiftTargetRpm_ = clampf(ratioTarget, idleRpm, safetyMaxRpm * 0.95f);
            shiftTargetTimer_ = 0.13f;
            if (projectedCoupledRpm > redline) {
                revLimitActive_ = true;
                autoBlipTimer_ = 0.0f;
            } else if (ignitionEnabled && smoothedThrottle_ < 0.35f &&
                       projectedCoupledRpm < redline * 0.98f) {
                const float rpmFactor =
                        clampf((std::max(rpm_, projectedCoupledRpm) - idleRpm) / 9000.0f, 0.0f, 1.0f);
                autoBlipDuration_ = 0.16f + 0.05f * rpmFactor;
                autoBlipTimer_ = autoBlipDuration_;
                autoBlipPeak_ = 0.62f + 0.26f * rpmFactor;
            } else {
                autoBlipTimer_ = 0.0f;
            }
            upshiftDipTimer_ = 0.0f;
            shiftBlendTimer_ = (gear_ >= 4) ? 0.072f : (gear_ == 3 ? 0.088f : 0.105f);
            lastShiftWasDownshift_ = true;
        } else {
            autoBlipTimer_ = 0.0f;
            const float upBlendDur = (gear_ >= 5) ? 0.055f : (gear_ == 4 ? 0.068f : (gear_ == 3 ? 0.080f : 0.095f));
            const float upTargetDur = (gear_ >= 5) ? 0.050f : (gear_ == 4 ? 0.064f : (gear_ == 3 ? 0.075f : 0.090f));
            if (ignitionEnabled && effThrottle < 0.18f && rpm_ <= idleRpm + 260.0f) {
                upshiftDipTimer_ = 0.10f + 0.02f * static_cast<float>(gear_ - 1);
                upshiftRecoveryTarget_ = idleRpm;
                upshiftRecoveryRate_ =
                        clampf(2200.0f - 250.0f * static_cast<float>(gear_ - 1), 800.0f, 2200.0f);
                shiftTargetRpm_ = std::max(
                        idleRpm * 0.72f,
                        rpm_ * (0.76f + 0.12f * clampf(stepFactor, 0.55f, 0.90f)));
                shiftTargetTimer_ = std::min(0.075f, upTargetDur);
            } else {
                const float ratioTarget = std::max(
                        idleRpm * 0.85f,
                        std::min(rpm_ * stepFactor, std::max(projectedCoupledRpm, rpm_ * stepFactor)));
                shiftTargetRpm_ = clampf(ratioTarget, idleRpm * 0.85f, safetyMaxRpm * 0.95f);
                shiftTargetTimer_ = upTargetDur;
                upshiftDipTimer_ = 0.0f;
            }
            shiftBlendTimer_ = upBlendDur;
            lastShiftWasDownshift_ = false;
        }
        clutchLocked_ = false;
        prevGear_ = gear_;
    } else if (gear_ != prevGear_) {
        // Trigger mechanical shift clunk on N -> 1 (strongest) or gear -> N (light fork click).
        const float bassWeight = 0.72f + 0.50f * smoothedExhaustBass_;
        const float cylWeight = (localCylinders_ <= 2) ? 1.15f : 1.0f;
        if (prevGear_ == 0 && gear_ == 1) {
            clunkEnv_ = 1.0f;
            clunkNoiseEnv_ = 0.95f;
            clunkFreqHz_ = 185.0f;
            clunkPhase_ = 0.0f;
            clunkGain_ = 0.92f * bassWeight * cylWeight;
            clutchCutDuration_ = 0.055f;
            clutchCutTimer_ = clutchCutDuration_;
            // Slight idle tug when engaging 1st from Neutral.
            shiftTargetRpm_ = std::max(idleRpm * 0.88f, rpm_ * 0.84f);
            shiftTargetTimer_ = 0.085f;
        } else if (gear_ == 0) {
            clunkEnv_ = 0.25f;
            clunkNoiseEnv_ = 0.42f;
            clunkFreqHz_ = 215.0f;
            clunkPhase_ = 0.0f;
            clunkGain_ = 0.36f;
            clutchCutDuration_ = 0.040f;
            clutchCutTimer_ = clutchCutDuration_;
            shiftTargetTimer_ = 0.0f;
        } else {
            clunkEnv_ = 0.55f;
            clunkNoiseEnv_ = 0.65f;
            clunkFreqHz_ = 175.0f;
            clunkPhase_ = 0.0f;
            clunkGain_ = 0.58f * bassWeight * cylWeight;
            clutchCutDuration_ = 0.048f;
            clutchCutTimer_ = clutchCutDuration_;
            shiftTargetTimer_ = 0.0f;
        }
        prevGear_ = gear_;
        clutchLocked_ = false;
    }

    // Trigger shift clunk for engaged gear-to-gear shifts (shorter cut & softer in 4th-6th).
    const float expectedBlendDur = lastShiftWasDownshift_
            ? ((gear_ >= 4) ? 0.072f : (gear_ == 3 ? 0.088f : 0.105f))
            : ((gear_ >= 5) ? 0.055f : (gear_ == 4 ? 0.068f : (gear_ == 3 ? 0.080f : 0.095f)));
    if (shiftBlendTimer_ >= expectedBlendDur - 0.001f && clutchCutTimer_ <= 0.001f) {
        const float bassWeight = 0.72f + 0.45f * smoothedExhaustBass_;
        const float isLowShift = (gear_ <= 2) ? 0.68f : ((gear_ <= 4) ? 0.44f : 0.30f);
        clunkEnv_ = isLowShift;
        clunkNoiseEnv_ = isLowShift * 0.80f;
        clunkFreqHz_ = 135.0f + 15.0f * (lastShiftWasDownshift_ ? 1.0f : 0.0f);
        clunkPhase_ = 0.0f;
        clunkGain_ = (0.48f + 0.14f * (lastShiftWasDownshift_ ? 1.0f : 0.0f)) * bassWeight;
        if (lastShiftWasDownshift_) {
            clutchCutDuration_ = (gear_ >= 4) ? 0.028f : (gear_ == 3 ? 0.036f : 0.046f);
        } else {
            clutchCutDuration_ = (gear_ >= 5) ? 0.025f : (gear_ == 4 ? 0.034f : (gear_ == 3 ? 0.040f : 0.048f));
        }
        clutchCutTimer_ = clutchCutDuration_;
    }

    if (clutchCutTimer_ > 0.0f) clutchCutTimer_ = std::max(0.0f, clutchCutTimer_ - dt);
    if (shiftTargetTimer_ > 0.0f) shiftTargetTimer_ = std::max(0.0f, shiftTargetTimer_ - dt);
    if (shiftBlendTimer_ > 0.0f) shiftBlendTimer_ = std::max(0.0f, shiftBlendTimer_ - dt);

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
            const bool canSporadicPop =
                    (mechOverRevTimer_ >= 0.32f && overRevPopCooldown_ <= 0.0f &&
                     smoothedBackfireFreq_ > 0.08f &&
                     (nextLcg() & 0xFFu) < static_cast<uint32_t>(4 + 14 * smoothedBackfireFreq_));
            if ((canInitialPop || canSporadicPop) &&
                localBackfireEnabled_ && smoothedBackfireIntensity_ > 0.05f && popEnv_ < 0.16f) {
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
            revLimitGateOpen_ = (revLimitPhase_ < 0.36f);
        }

        if (!mechOverRev && prevRevLimitGateOpen_ && !revLimitGateOpen_ && !throttleClosed &&
            localBackfireEnabled_ && smoothedBackfireIntensity_ > 0.08f && popEnv_ < 0.14f) {
            if ((nextLcg() & 3u) < 2u) {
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

    float torque = 0.0f;
    const bool clutchCutActive = (clutchCutTimer_ > 0.0f);
    if (ignitionEnabled && !clutchCutActive && (!revLimitActive_ || revLimitGateOpen_)) {
        torque = torqueFactor(rpm_) * 128.0f * effThrottle * revScale;
        if (rpm_ < idleRpm + 180.0f) {
            torque += std::max(0.0f, idleRpm - rpm_) * 0.07f + 4.5f;
        }
    }
    const float friction = 5.5f + 0.0018f * rpm_;
    const bool gearEngaged = (gear_ >= 1 && gear_ <= kNumGears);

    if (!gearEngaged) {
        clutchLocked_ = false;
        const float inertia = (localCylinders_ <= 2) ? 0.032f : 0.022f;
        if (ignitionEnabled) {
            if (throttleClosed && rpm_ > idleRpm + 50.0f) {
                const float decelRpmPerSec = 1600.0f + 3400.0f * smoothedEngineBrake_;
                rpm_ = std::max(idleRpm, rpm_ - decelRpmPerSec * dt);
            } else {
                const float dOmega = (torque - friction) / inertia;
                const float omega = rpm_ * kTwoPi / 60.0f + dOmega * dt;
                rpm_ = omega * 60.0f / kTwoPi;
                if (rpm_ < idleRpm * 0.96f && throttleClosed) rpm_ = idleRpm * 0.96f;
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
        const float effectiveClosedFactor = (mechOverRev || !ignitionEnabled) ? 1.0f : (1.0f - effThrottle);

        float force = torque * ratio * kDrivetrainEff / kWheelRadius;
        if (force > 5200.0f) force = 5200.0f;
        if (revLimitActive_ && rpm_ >= redline) force = 0.0f;

        const float drag = 0.14f * speedMps_ * speedMps_;
        const float rolling = speedMps_ > 0.05f ? 32.0f : 0.0f;
        const float engineBrakeForce =
                (speedMps_ > 0.05f)
                        ? (friction * ratio * (0.95f * brakeMult) / kWheelRadius) *
                                  effectiveClosedFactor
                        : 0.0f;

        float accel = (force - (drag + rolling + engineBrakeForce)) / kVehicleMass;

        if ((throttleClosed || mechOverRev || !ignitionEnabled) && speedMps_ > 0.05f) {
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
            if (speedMps_ > 0.35f && coupledRpm > idleRpm * 0.65f) {
                // Keep engine spinning with rear wheel via engine braking when ignition is cut in gear.
                clutchLocked_ = true;
                rpm_ += (coupledRpm - rpm_) * std::min(1.0f, 18.0f * dt);
            } else {
                clutchLocked_ = false;
                rpm_ = rpm_ - (2200.0f + 900.0f * smoothedEngineBrake_) * dt;
            }
        } else if (clutchCutTimer_ > 0.0f) {
            // Brief clutch-pull gap: engine unloads slightly before engaging the next gear.
            rpm_ = std::max(idleRpm, rpm_ - (650.0f + 450.0f * smoothedEngineBrake_) * dt);
        } else if (shiftTargetTimer_ > 0.0f) {
            const float rampRate = lastShiftWasDownshift_ ? 22.0f : 20.0f;
            rpm_ += (shiftTargetRpm_ - rpm_) * std::min(1.0f, rampRate * dt);
            if (lastShiftWasDownshift_ && rpm_ >= redline) revLimitActive_ = true;
            if (std::fabs(shiftTargetRpm_ - rpm_) < 45.0f) shiftTargetTimer_ = 0.0f;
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
            if (coupledRpm < idleRpm * 0.94f && effThrottle < 0.05f) clutchLocked_ = false;
            if (!clutchLocked_ && shiftBlendTimer_ <= 0.0f &&
                coupledRpm >= std::max(idleRpm, rpm_ - 120.0f)) {
                clutchLocked_ = true;
            }

            if (clutchLocked_) {
                const float maxDelta = 6500.0f * dt;
                const float diff = (coupledRpm - rpm_) * std::min(1.0f, 20.0f * dt);
                rpm_ += clampf(diff, -maxDelta, maxDelta);
            } else if (coupledRpm > rpm_ + 40.0f && shiftBlendTimer_ > 0.0f) {
                rpm_ += (coupledRpm - rpm_) * std::min(1.0f, 26.0f * dt);
                if (coupledRpm - rpm_ < 60.0f) clutchLocked_ = true;
            } else {
                const float gIdx = static_cast<float>(gear_ - 1);
                const float slipInertia = 0.062f + 0.024f * gIdx + 0.0032f * gIdx * gIdx;
                const float gearLoadDrag =
                        (12.0f * gIdx) *
                        (0.35f + 0.65f * clampf(rpm_ / std::max(redline, 1000.0f), 0.0f, 1.0f));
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
                if (nextRpm < coupledRpm) {
                    const float maxBumpJump = 5500.0f * dt;
                    nextRpm = std::min(coupledRpm, nextRpm + maxBumpJump);
                }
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
        for (int32_t i = 0; i < numFrames * ch; ++i) interleavedOut[i] = 0.0f;
        return;
    }

    applyConfigIfChanged();

    throttleTarget_ = clampf(ctlThrottle_.load(std::memory_order_relaxed), 0.0f, 1.0f);
    masterGainTarget_ = clampf(ctlMasterGain_.load(std::memory_order_relaxed), 0.0f, 1.0f);

    const float sr = static_cast<float>(sampleRate_);
    const float dt = 1.0f / sr;
    const int32_t channels = channelCount_;

    for (int32_t frame = 0; frame < numFrames; ++frame) {
        smoothedThrottle_ += throttleSmoothCoef_ * (throttleTarget_ - smoothedThrottle_);
        smoothedGain_ += gainSmoothCoef_ * (masterGainTarget_ - smoothedGain_);
        smoothedRevResponse_ += paramSmoothCoef_ * (localRevResponse_ - smoothedRevResponse_);
        smoothedEngineBrake_ += paramSmoothCoef_ * (localEngineBrakeIntensity_ - smoothedEngineBrake_);
        smoothedRevLimitFreqHz_ += paramSmoothCoef_ * (localRevLimitFreqHz_ - smoothedRevLimitFreqHz_);
        smoothedCombustionCrispness_ +=
                paramSmoothCoef_ * (localCombustionCrispness_ - smoothedCombustionCrispness_);
        smoothedExhaustFlow_ += paramSmoothCoef_ * (localExhaustFlow_ - smoothedExhaustFlow_);
        smoothedToneThickness_ += paramSmoothCoef_ * (localToneThickness_ - smoothedToneThickness_);
        smoothedHighRpmHowl_ += paramSmoothCoef_ * (localHighRpmHowl_ - smoothedHighRpmHowl_);
        smoothedIntakeRoar_ += paramSmoothCoef_ * (localIntakeRoar_ - smoothedIntakeRoar_);
        smoothedExhaustBass_ += paramSmoothCoef_ * (localExhaustBass_ - smoothedExhaustBass_);
        smoothedBackfireFreq_ += paramSmoothCoef_ * (localBackfireFrequency_ - smoothedBackfireFreq_);
        smoothedBackfireIntensity_ +=
                paramSmoothCoef_ * (localBackfireIntensity_ - smoothedBackfireIntensity_);
        smoothedBackfireTone_ += paramSmoothCoef_ * (localBackfireTone_ - smoothedBackfireTone_);

        float autoBlipEnv = 0.0f;
        if (autoBlipTimer_ > 0.0f) {
            const float norm = 1.0f - (autoBlipTimer_ / std::max(autoBlipDuration_, 0.001f));
            const float shaped = (norm < 0.18f) ? (norm / 0.18f) : (1.0f - (norm - 0.18f) / 0.82f);
            autoBlipEnv = autoBlipPeak_ * clampf(shaped, 0.0f, 1.0f);
            autoBlipTimer_ = std::max(0.0f, autoBlipTimer_ - dt);
        }

        const float rawT = clampf(smoothedThrottle_, 0.0f, 1.0f);
        const float shapedT = std::pow(rawT, 1.6f);
        const float effThrottle = clampf(std::max(shapedT, autoBlipEnv), 0.0f, 1.0f);
        const float rpmNormClamped = clampf(rpm_ / 18000.0f, 0.0f, 1.0f);

        const float dfcoTarget = dfcoActive_ ? 1.0f : 0.0f;
        const float dfcoCoef = (dfcoTarget > dfcoMix_) ? dfcoAttackCoef_ : dfcoReleaseCoef_;
        dfcoMix_ += dfcoCoef * (dfcoTarget - dfcoMix_);
        if (!(dfcoMix_ == dfcoMix_)) dfcoMix_ = 0.0f;
        dfcoMix_ = clampf(dfcoMix_, 0.0f, 1.0f);

        if (controlCounter_ <= 0) {
            controlCounter_ = kControlTickSamples;
            const bool ignitionEnabled =
                    localCfgIgnition_ && ctlIgnitionEnabled_.load(std::memory_order_relaxed);
            gear_ = clampi(ctlGear_.load(std::memory_order_relaxed), 0, kNumGears);
            updatePhysics(effThrottle, ignitionEnabled);

            // Dynamic psychoacoustic tilt: deepen shelf above 4,500 RPM to suppress 1.5-3.8 kHz masking.
            const float highMaskRamp = clampf((rpm_ - 4500.0f) / 6500.0f, 0.0f, 1.0f);
            const float targetTiltDb = -3.8f - 3.8f * highMaskRamp;
            if (std::fabs(targetTiltDb - masterEarTiltDb_) > 0.15f) {
                masterEarTiltDb_ = targetTiltDb;
                masterEarTilt_.setHighShelf(1200.0f, masterEarTiltDb_, 0.70f, sr);
            }

            exhaust_.setParams(localExhaustFreqHz_, localExhaustResonance_,
                               localExhaustOpenness_, localCylinders_,
                               smoothedHighRpmHowl_, smoothedExhaustBass_,
                               rpmNormClamped, smoothedToneThickness_, effThrottle,
                               dfcoMix_, rpm_);

            // Update airbox Helmholtz & runner formant resonators when RPM or throttle changes.
            if (std::fabs(effThrottle - intakeThrottlePrev_) > 0.015f ||
                std::fabs(rpm_ - intakeRpmPrev_) > 120.0f) {
                intakeThrottlePrev_ = effThrottle;
                intakeRpmPrev_ = rpm_;
                const float cylFactor = (localCylinders_ == 1) ? 0.88f :
                                        (localCylinders_ == 2) ? 0.96f :
                                        (localCylinders_ <= 4) ? 1.08f : 1.18f;
                const float helmHz = clampf((115.0f + 78.0f * rpmNormClamped) * cylFactor,
                                            95.0f, 260.0f);
                const float helmGainDb = 5.5f + 7.5f * effThrottle;
                intakeHelmholtz_.setPeaking(helmHz, 3.0f, helmGainDb, sr);

                const float formantHz = clampf(390.0f + 340.0f * effThrottle + 120.0f * rpmNormClamped,
                                               360.0f, 880.0f);
                const float formantGainDb = 2.0f + 6.0f * effThrottle;
                intakeFormant_.setPeaking(formantHz, 1.9f, formantGainDb, sr);
            }

            const float popLpHz = 420.0f * std::pow(1800.0f / 420.0f, smoothedBackfireTone_);
            popLpCoef_ = onePoleLpCoef(popLpHz, sr);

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
                if ((nextLcg() & 0xFFFFu) < static_cast<uint32_t>(prob * 65536.0f)) {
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
                        const uint32_t thresh =
                                static_cast<uint32_t>(4.0f + smoothedBackfireFreq_ * 10.0f);
                        if ((nextLcg() & 15u) < thresh) {
                            multiPopCount_ = 1 + static_cast<int>(
                                                         nextLcg() %
                                                         static_cast<uint32_t>(maxPops - 1));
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
        const bool isOverRevAudio = ignitionEnabled && (rpm_ > localRedlineRpm_ + 100.0f);

        const float gateTarget = sparkAllowed ? 1.0f : (isOverRevAudio ? 0.65f : 0.0f);
        sparkGateSmooth_ += sparkGateSmoothCoef_ * (gateTarget - sparkGateSmooth_);

        // Lift-off detection & air-column rebound thud (zero allocation, smooth envelope).
        if (liftThudCooldown_ > 0.0f) liftThudCooldown_ = std::max(0.0f, liftThudCooldown_ - dt);
        liftLoadMemory_ = std::max(smoothedThrottle_, liftLoadMemory_ * liftLoadMemoryDecay_);
        if (!(liftLoadMemory_ == liftLoadMemory_)) liftLoadMemory_ = 0.0f;
        if (smoothedThrottle_ > 0.12f) liftOffLatched_ = false;
        if (!liftOffLatched_ && prevRenderThrottle_ > 0.045f && smoothedThrottle_ <= 0.045f &&
            ignitionEnabled && rpm_ > localIdleRpm_ + 550.0f && liftLoadMemory_ > 0.12f &&
            liftThudCooldown_ <= 0.0f) {
            const float load = clampf(liftLoadMemory_, 0.0f, 1.0f);
            const float rev = clampf((rpm_ - localIdleRpm_) / 7000.0f, 0.25f, 1.0f);
            const float strength = load * rev;
            liftThudEnv_ = std::max(liftThudEnv_, 0.16f + 0.24f * strength);
            liftThudPuffEnv_ = std::max(liftThudPuffEnv_, 0.14f + 0.20f * strength);
            liftThudFreqHz_ =
                    clampf(localExhaustFreqHz_ * 0.76f * (0.88f + 0.12f * rpmNormClamped), 58.0f, 108.0f);
            liftThudPhase_ = 0.0f;
            liftThudCooldown_ = 0.30f;
            liftOffLatched_ = true;
        }
        prevRenderThrottle_ = smoothedThrottle_;

        // Separate combustion (stops when ignition OFF) vs mechanical/pumping (continues while spinning).
        const float combustTarget = (ignitionEnabled && rpm_ > 30.0f) ? 1.0f : 0.0f;
        combustMix_ += combustMixCoef_ * (combustTarget - combustMix_);
        const float motorTarget = (rpm_ > 60.0f) ? 1.0f : 0.0f;
        motoringMix_ += motoringMixCoef_ * (motorTarget - motoringMix_);

        // ---- Crank angle advance (with subtle speed ripple on 1-2 cyl for authentic thump) ----
        const float rippleAmt = (localCylinders_ == 1)
                                        ? 0.055f * (1.0f - 0.65f * rpmNormClamped)
                                        : (localCylinders_ == 2 ? 0.022f * (1.0f - 0.65f * rpmNormClamped) : 0.0f);
        const float speedRipple = 1.0f + rippleAmt * std::sin(static_cast<float>(crankAngle_) * (kPi / 180.0f));
        const double prevAngle = crankAngle_;
        double curAngle = prevAngle +
                          (static_cast<double>(rpm_) * static_cast<double>(speedRipple) / 60.0) *
                                  (static_cast<double>(kCycleDeg) * 0.5) * static_cast<double>(dt);
        if (curAngle >= static_cast<double>(kCycleDeg)) {
            curAngle = std::fmod(curAngle, static_cast<double>(kCycleDeg));
        }
        if (curAngle < 0.0) curAngle = 0.0;
        crankAngle_ = curAngle;

        const float cylinders = static_cast<float>(std::max(1, localCylinders_));
        const float firingFreq = std::max((rpm_ / 60.0f) * cylinders * 0.5f, 4.0f);
        const float firingInterval = 1.0f / firingFreq;

        // ---- Per-cylinder pulse train & exhaust-valve modulation (fixes uneven crank angles!) ----
        const float pulseWindowDeg = (localCylinders_ == 1) ? 105.0f :
                                     (localCylinders_ == 2) ? 118.0f :
                                     (localCylinders_ == 3) ? 128.0f : 138.0f;
        const float valveWindowDeg = 190.0f;
        // Sharpness shapes the actual combustion pressure rise (not just white noise).
        const float crispPow = 1.45f - 0.72f * smoothedCombustionCrispness_;

        float perCylCombust = 0.0f;
        float perCylMotoring = 0.0f;
        float perCylIntake = 0.0f;
        float valveOpenSum = 0.0f;
        float fired = 0.0f;
        const int activeCyls = (localAngleCount_ > 0) ? localAngleCount_ : localCylinders_;
        const float cylNorm = 1.0f / std::sqrt(static_cast<float>(std::max(1, activeCyls)));

        for (int i = 0; i < activeCyls; ++i) {
            const float fireAngle = (localAngleCount_ > 0)
                                            ? localAngles_[i]
                                            : (static_cast<float>(i) * (kCycleDeg / static_cast<float>(activeCyls)));
            bool crossed;
            if (curAngle >= prevAngle) {
                crossed = (static_cast<double>(fireAngle) > prevAngle &&
                           static_cast<double>(fireAngle) <= curAngle);
            } else {
                crossed = (static_cast<double>(fireAngle) > prevAngle ||
                           static_cast<double>(fireAngle) <= curAngle);
            }
            if (crossed) {
                fired += 1.0f;
                cylJitter_[i] = 0.80f + 0.40f * (static_cast<float>(nextLcg() & 0xFFu) / 255.0f);
            }

            const float relDeg = wrap720(static_cast<float>(curAngle) - fireAngle);

            // Exhaust valve opening envelope (properly in 0..720 degrees, per cylinder!).
            if (relDeg < valveWindowDeg) {
                const float vn = relDeg / valveWindowDeg;
                valveOpenSum += std::sin(vn * kPi);
            }

            // Active cylinder combustion & motoring pumping pulse.
            if (relDeg < pulseWindowDeg) {
                const float u = relDeg / pulseWindowDeg;
                const float envWin = std::sin(u * kPi);
                const float rawTbl = lookupCombustion(std::pow(u, crispPow));
                const float cylGain = cylAsym_[i & 7] * cylJitter_[i];
                // Frequency-guarded harmonic shimmer (prevents shrill 3kHz whistle on 5-6 cyl high RPM).
                const float cylHowlGain = (localCylinders_ == 1) ? 0.12f :
                                          (localCylinders_ <= 3) ? 0.24f :
                                          (localCylinders_ == 4) ? 0.22f :
                                          (localCylinders_ == 5) ? 0.16f : 0.13f;
                const float shimmerHz = (rpm_ / 60.0f) * (360.0f / pulseWindowDeg) * 3.0f;
                const float shimmerFade = clampf((1500.0f - shimmerHz) / 600.0f, 0.0f, 1.0f);
                const float howlAmt = smoothedHighRpmHowl_ * rpmNormClamped * cylHowlGain * shimmerFade * 0.60f;
                const float shimmer = std::sin(kTwoPi * u * 3.0f) * envWin * howlAmt;
                perCylCombust += (rawTbl * envWin + shimmer) * cylGain;

                // Air compression/vent pumping pulse (alive even when ignition is OFF!).
                // Pressure-puff shape avoids a dominant pitch-tracked sine during DFCO.
                perCylMotoring += (envWin * envWin * 0.62f + envWin * 0.26f +
                                   std::sin(u * kTwoPi) * envWin * 0.12f) *
                                  cylAsym_[i & 7];
            }

            // Intake valve opening pulse (360 deg offset from combustion in 4-stroke cycle).
            const float inDeg = wrap720(relDeg - 360.0f);
            constexpr float kIntakeWinDeg = 180.0f;
            if (inDeg < kIntakeWinDeg) {
                const float iu = inDeg / kIntakeWinDeg;
                const float inWin = std::sin(iu * kPi);
                // Smooth asymmetric suction pulse + subtle 2nd harmonic runner bark.
                perCylIntake += (inWin * inWin * 0.72f +
                                 std::sin(kTwoPi * iu * 2.0f) * inWin * 0.16f) *
                                cylAsym_[i & 7];
            }
        }
        const float valveOpen = clampf(valveOpenSum * 0.85f, 0.0f, 1.0f);

        // Spark-triggered impulse & low-mid body thump (retains crisp single-cyl crest factor).
        if (fired > 0.0f && (sparkAllowed || isOverRevAudio) && combustMix_ > 0.02f) {
            const float f = std::min(fired, 2.0f);
            const float ampJitter = 0.90f + 0.20f * (static_cast<float>(nextLcg() & 0xFFu) / 255.0f);
            pulseJitterDecay_ = 0.92f + 0.16f * (static_cast<float>(nextLcg() & 0xFFu) / 255.0f);

            ignitionFast_ = std::min(ignitionFast_ + 0.78f * f * ampJitter, 1.65f);
            ignitionSlow_ = std::min(ignitionSlow_ + 0.42f * f * ampJitter, 1.05f);

            // Re-trigger thump phase for crisp uneven firing rhythm on twins/triples.
            if (localCylinders_ <= 3 || thumpEnv_ < 0.25f) {
                thumpPhase_ = 0.0f;
            }
            thumpEnv_ = std::min(thumpEnv_ + 0.72f * f * ampJitter, 1.25f);
            thumpFreqHz_ = (localCylinders_ == 1)
                                   ? (68.0f + 26.0f * rpmNormClamped)
                                   : (82.0f + 38.0f * rpmNormClamped);

            // Trigger deterministic canister low-end boom pulse (replaces windy white noise).
            if (localCylinders_ <= 2 || canisterEnv_ < 0.28f) {
                canisterPhase_ = 0.0f;
            }
            canisterEnv_ = std::min(canisterEnv_ + 0.68f * f * ampJitter, 1.20f);
            canisterFreqHz_ = clampf(localExhaustFreqHz_ * (0.95f + 0.28f * rpmNormClamped), 92.0f, 168.0f);
            canisterPunchPhase_ = 0.0f;
            canisterPunchEnv_ = std::min(canisterPunchEnv_ + 0.85f * f * ampJitter, 1.35f);
            canisterPunchFreqHz_ = clampf(195.0f + 290.0f * rpmNormClamped, 195.0f, 485.0f);

            crackEnv_ = std::min(crackEnv_ + 0.65f * f * ampJitter, 1.15f);
            flowPulseEnv_ = std::min(flowPulseEnv_ + 0.85f * f, 1.15f);
        }

        const float widthScale = (localCylinders_ == 1) ? 0.11f :
                                 (localCylinders_ == 2) ? 0.14f : 0.18f;
        const float fastTau = clampf(firingInterval * widthScale * pulseJitterDecay_, 0.00030f, 0.0038f);
        const float slowTau = clampf(fastTau * 2.2f, 0.00070f, 0.0090f);
        ignitionFast_ *= std::exp(-dt / fastTau);
        ignitionSlow_ *= std::exp(-dt / slowTau);

        const float rawBipolar = ignitionFast_ - ignitionSlow_;
        ignitionSmooth_ += ignitionAttackCoef_ * (rawBipolar - ignitionSmooth_);

        const float thumpTau = clampf(firingInterval * (localCylinders_ == 1 ? 0.20f : 0.26f),
                                      0.0007f, 0.0082f);
        thumpEnv_ *= std::exp(-dt / thumpTau);
        thumpPhase_ += thumpFreqHz_ * dt;
        if (thumpPhase_ >= 1.0f) thumpPhase_ -= std::floor(thumpPhase_);
        const float tp = kTwoPi * thumpPhase_;
        const float thumpWave = (0.62f * std::sin(tp) +
                                 0.28f * std::sin(2.0f * tp) +
                                 0.12f * std::sin(3.0f * tp)) * thumpEnv_;

        // Dynamic crack decay strictly shorter than firing interval -> zero multi-cyl static saturation!
        const float crackTau = clampf(firingInterval * (localCylinders_ == 1 ? 0.10f : 0.13f),
                                      0.00042f, 0.0026f);
        crackEnv_ *= std::exp(-dt / crackTau);
        const float crackRaw = nextNoise();
        crackHpState_ = crackHpCoef_ * (crackHpState_ + crackRaw - crackHpPrevIn_);
        crackHpPrevIn_ = crackRaw;
        crackLpState_ += crackLpCoef_ * (crackHpState_ - crackLpState_);
        if (!(crackLpState_ == crackLpState_)) crackLpState_ = 0.0f;
        const float cylCrackAtten = (localCylinders_ == 1) ? 0.72f :
                                    (localCylinders_ == 2) ? 0.50f : 0.34f;
        const float crackSig =
                crackLpState_ * crackEnv_ * (0.95f * smoothedCombustionCrispness_ * cylCrackAtten);

        // Pulse-modulated exhaust gas flow noise (greatly reduced floor on multi-cylinder).
        const float flowTau = clampf(firingInterval * 0.30f, 0.0009f, 0.014f);
        flowPulseEnv_ *= std::exp(-dt / flowTau);
        const float flowRaw = nextNoise();
        flowHpState_ = flowHpCoef_ * (flowHpState_ + flowRaw - flowHpPrevIn_);
        flowHpPrevIn_ = flowRaw;
        flowLpState_ += flowLpCoef_ * (flowHpState_ - flowLpState_);
        if (!(flowLpState_ == flowLpState_)) flowLpState_ = 0.0f;
        const float flowFloor = (localCylinders_ == 1) ? 0.02f : 0.04f;
        const float overRevPumpBoost = isOverRevAudio ? 0.25f : 0.0f;
        const float flowAmp =
                (smoothedExhaustFlow_ * (0.14f + 0.34f * effThrottle) + overRevPumpBoost) *
                (flowFloor + (1.0f - flowFloor) * flowPulseEnv_) *
                (0.28f + 0.72f * sparkGateSmooth_);
        const float flowSig = flowLpState_ * flowAmp;

        // Physics-based airbox intake roar:
        // Deterministic intake-valve pulse excites Helmholtz cavity + runner formant;
        // broadband throttle turbulence stays a subtle edge rather than white-noise rush.
        const float intakeRaw = nextNoise();
        intakeHpState_ = intakeHpCoef_ * (intakeHpState_ + intakeRaw - intakeHpPrevIn_);
        intakeHpPrevIn_ = intakeRaw;
        intakeLpState_ += intakeLpCoef_ * (intakeHpState_ - intakeLpState_);
        if (!(intakeLpState_ == intakeLpState_)) intakeLpState_ = 0.0f;
        const float intakePulseSrc = perCylIntake * cylNorm * 0.85f;
        const float noiseEdgeGain = 0.12f + 0.14f * (1.0f - effThrottle);
        const float intakeExc = intakePulseSrc +
                                intakeLpState_ * noiseEdgeGain * (0.30f + 0.70f * flowPulseEnv_);
        float intakeRes = intakeHelmholtz_.process(intakeExc);
        intakeRes = intakeFormant_.process(intakeRes);
        const float intakeThrottleCurve = effThrottle * 0.62f + effThrottle * effThrottle * 0.38f;
        // High-RPM closed-throttle overrun still draws strong vacuum pulses through the airbox.
        const float overrunIntakeLift = dfcoMix_ * (0.28f * rpmNormClamped);
        const float intakeAmp =
                smoothedIntakeRoar_ * (0.22f + 0.78f * intakeThrottleCurve + overrunIntakeLift) *
                (0.45f + 0.35f * rpmNormClamped) * (0.40f + 0.60f * combustMix_);
        const float intakeSig = fastTanh(intakeRes * 1.15f) * intakeAmp;

        // 1st-order crank reciprocating vibration (retained on 1-cyl too!) & 0.5-order rumble.
        const float crankFreq = rpm_ / 60.0f;
        crankSinePhase_ += crankFreq * dt;
        if (crankSinePhase_ >= 1.0f) crankSinePhase_ -= std::floor(crankSinePhase_);
        const float crankSine = std::sin(kTwoPi * crankSinePhase_);

        subOctavePhase_ += (crankFreq * 0.5f) * dt;
        if (subOctavePhase_ >= 1.0f) subOctavePhase_ -= std::floor(subOctavePhase_);
        const float subSine = std::sin(kTwoPi * subOctavePhase_);

        const float mechOrderAmt = (localCylinders_ == 1) ? 0.14f :
                                   (localCylinders_ == 2) ? 0.11f : 0.08f;
        const float mechOrderWave = (crankSine * 0.65f + subSine * 0.35f) * mechOrderAmt;

        // High-vacuum intake-manifold airflow turbulence (broadband, low modulation depth).
        const float vacRaw = nextNoise();
        vacHpState_ = vacHpCoef_ * (vacHpState_ + vacRaw - vacHpPrevIn_);
        vacHpPrevIn_ = vacRaw;
        vacLpState_ += vacLpCoef_ * (vacHpState_ - vacLpState_);
        if (!(vacLpState_ == vacLpState_)) vacLpState_ = 0.0f;
        vacLp2State_ += vacLpCoef_ * (vacLpState_ - vacLp2State_);
        if (!(vacLp2State_ == vacLp2State_)) vacLp2State_ = 0.0f;
        vacPulseSmooth_ += vacPulseSmoothCoef_ * (flowPulseEnv_ - vacPulseSmooth_);
        if (!(vacPulseSmooth_ == vacPulseSmooth_)) vacPulseSmooth_ = 0.0f;
        // Tamed low-mid vacuum air pumping (eliminates loud wind-noise rush after full lift-off).
        const float vacMod = 0.55f + 0.45f * clampf(vacPulseSmooth_, 0.0f, 1.2f);
        const float vacTurbulence = vacLp2State_ * dfcoMix_ *
                                    (0.32f + 0.25f * smoothedIntakeRoar_) *
                                    (0.35f + 0.65f * rpmNormClamped) * 0.18f * vacMod;

        const float loadScale = 0.62f + 0.38f * effThrottle;
        const float driveGain = 1.05f + 0.65f * effThrottle;
        const float rpmGain = 0.85f + 0.15f * rpmNormClamped;
        // Retain lively exhaust blowdown & combustion grain during DFCO overrun.
        const float fuelScale = 1.0f - 0.42f * dfcoMix_;
        const float crackDfcoScale = 1.0f - 0.45f * dfcoMix_;

        // Active combustion excitation (per-cylinder voice sum dominates!).
        float combustExcitation = 0.0f;
        if (combustMix_ > 0.0005f) {
            const float pulseDrive = fastTanh(ignitionSmooth_ * driveGain) * 0.52f;
            const float cylVoiceSig = perCylCombust * cylNorm * 0.96f;
            const float thumpAmt = (localCylinders_ == 1) ? 0.58f :
                                   (localCylinders_ == 2) ? 0.46f : 0.30f;
            combustExcitation = ((cylVoiceSig + pulseDrive + thumpWave * thumpAmt +
                                  crackSig * crackDfcoScale + mechOrderWave) *
                                         loadScale * rpmGain * sparkGateSmooth_ +
                                 flowSig * 0.80f * crackDfcoScale) *
                                combustMix_ * fuelScale;
        }

        // Motoring / ignition-off / DFCO pumping sound (keeps breathing as RPM coasts down!).
        float motoringExcitation = 0.0f;
        if (motoringMix_ > 0.0005f) {
            const float motorRpmScale = clampf((rpm_ - 60.0f) / 4500.0f, 0.0f, 1.0f);
            // Audible muffled pumping when ignition is off; DFCO keeps rhythmic pumping alive.
            const float rawMotor = perCylMotoring * cylNorm * 0.92f +
                                   mechOrderWave * 0.18f * (1.0f - 0.45f * dfcoMix_);
            motoringLpState_ += motoringLpCoef_ * (rawMotor - motoringLpState_);
            if (!(motoringLpState_ == motoringLpState_)) motoringLpState_ = 0.0f;
            const float offBoost = (1.0f - combustMix_) * 1.05f +
                                   0.18f * (1.0f - dfcoMix_) + 0.38f * dfcoMix_;
            motoringExcitation = motoringLpState_ * offBoost * (0.30f + 0.70f * motorRpmScale) *
                                 motoringMix_;
        }

        // Lift-off transient: damped air-column rebound + short broadband puff.
        liftThudPhase_ += liftThudFreqHz_ * dt;
        if (liftThudPhase_ >= 1.0f) liftThudPhase_ -= std::floor(liftThudPhase_);
        const float thudWave =
                (std::sin(kTwoPi * liftThudPhase_) +
                 0.16f * std::sin(2.0f * kTwoPi * liftThudPhase_)) * liftThudEnv_;
        liftThudEnv_ *= liftThudDecay_;

        const float liftPuffRaw = nextNoise();
        liftPuffHpState_ = liftPuffHpCoef_ * (liftPuffHpState_ + liftPuffRaw - liftPuffHpPrevIn_);
        liftPuffHpPrevIn_ = liftPuffRaw;
        liftPuffLpState_ += liftPuffLpCoef_ * (liftPuffHpState_ - liftPuffLpState_);
        if (!(liftPuffLpState_ == liftPuffLpState_)) liftPuffLpState_ = 0.0f;
        const float liftPuffWave = liftPuffLpState_ * liftThudPuffEnv_;
        liftThudPuffEnv_ *= liftThudPuffDecay_;

        const float liftThudDrive = thudWave * 0.14f + liftPuffWave * 0.38f;
        const float cleanExcitation =
                preExhaustDc_.process(combustExcitation + motoringExcitation + liftThudDrive +
                                      vacTurbulence * 0.65f);

        // Gentle AM combustion turbulence (kept low to eliminate multi-cyl fizz).
        const float turbRaw = nextNoise() * flowPulseEnv_ * (0.35f + 0.65f * effThrottle);
        turbLpState_ += 0.14f * (turbRaw - turbLpState_);
        if (!(turbLpState_ == turbLpState_)) turbLpState_ = 0.0f;
        const float amCombustNoise =
                turbLpState_ * (0.04f + 0.06f * smoothedCombustionCrispness_) *
                combustMix_ * sparkGateSmooth_ * crackDfcoScale;

        // Engine-block structural rumble bypass (~215 Hz LP, alive on motoring too).
        const float blockSrc = perCylCombust * cylNorm * 0.48f * combustMix_ * fuelScale +
                               motoringLpState_ * 0.42f * (1.0f - 0.35f * dfcoMix_) +
                               crankSine * 0.16f * (1.0f - 0.45f * dfcoMix_);
        blockLpState_ += blockLpCoef_ * (blockSrc - blockLpState_);
        if (!(blockLpState_ == blockLpState_)) blockLpState_ = 0.0f;
        const float blockRumble = blockLpState_ * (0.20f + 0.22f * smoothedExhaustBass_) *
                                  (0.48f + 0.52f * loadScale) *
                                  (1.0f + 0.55f * rpmNormClamped) * motoringMix_;

        // ---- Deterministic straight-through canister boom (zero wind noise floor) ----
        const float canisterTau = clampf(firingInterval * (localCylinders_ <= 2 ? 0.32f : 0.45f),
                                         0.0020f, 0.0110f);
        canisterEnv_ *= std::exp(-dt / canisterTau);
        canisterPhase_ += canisterFreqHz_ * dt;
        if (canisterPhase_ >= 1.0f) canisterPhase_ -= std::floor(canisterPhase_);
        const float cp = kTwoPi * canisterPhase_;
        const float canisterTone = (0.64f * std::sin(cp) +
                                    0.28f * std::sin(2.0f * cp) +
                                    0.12f * std::sin(3.0f * cp)) * canisterEnv_;
        // Very subtle AM-gated exhaust grit (never broadband rushing wind).
        canisterGritLp_ += 0.12f * (nextNoise() * flowPulseEnv_ - canisterGritLp_);
        if (!(canisterGritLp_ == canisterGritLp_)) canisterGritLp_ = 0.0f;
        const float boomDfcoFloor = 1.0f - 0.42f * dfcoMix_;
        const float boomRpmScale = 0.85f + 0.65f * rpmNormClamped;
        const float boomGain = (0.28f + 0.44f * smoothedExhaustBass_) *
                               (0.62f + 0.38f * effThrottle) * boomDfcoFloor *
                               boomRpmScale * (0.35f + 0.65f * combustMix_);
        // 180-550 Hz short combustion impact punch cuts through high-RPM masking above 5,000 RPM.
        const float punchTau = clampf(firingInterval * 0.24f, 0.0012f, 0.0045f);
        canisterPunchEnv_ *= std::exp(-dt / punchTau);
        canisterPunchPhase_ += canisterPunchFreqHz_ * dt;
        if (canisterPunchPhase_ >= 1.0f) canisterPunchPhase_ -= std::floor(canisterPunchPhase_);
        const float punchWave = std::sin(kTwoPi * canisterPunchPhase_) * canisterPunchEnv_;
        const float punchBoost = 0.35f + 0.65f * clampf((rpm_ - 3500.0f) / 6500.0f, 0.0f, 1.0f);
        const float canisterPunch = punchWave * punchBoost * (0.28f + 0.32f * smoothedExhaustBass_) *
                                    (0.55f + 0.45f * effThrottle) * combustMix_ * boomDfcoFloor;

        const float canisterBoom =
                warmExhaustShape(canisterTone + canisterGritLp_ * 0.08f, 0.30f) * boomGain;

        // ---- Smooth clutch-cut dip during gear shift gap (~10 ms ramp, no hard click) ----
        const float shiftDipTarget = (clutchCutTimer_ > 0.0f) ? 0.48f : 1.0f;
        shiftDipGain_ += (shiftDipTarget - shiftDipGain_) * std::min(1.0f, 100.0f * dt);

        // ---- Exhaust DSP ----
        const float wet = exhaust_.process(cleanExcitation + amCombustNoise, valveOpen);
        const float openScale = 0.62f + 0.48f * localExhaustOpenness_;
        const float popDuck = 1.0f - 0.26f * clampf(popEnv_, 0.0f, 1.0f);
        // Route airbox intake, canister boom & mid-bass punch directly to preMaster.
        float preMaster = ((wet * exhaust_.wetMix() + cleanExcitation * exhaust_.dryMix()) * openScale +
                           blockRumble + intakeSig * 0.44f + canisterBoom * 0.44f +
                           canisterPunch * 0.36f) *
                          shiftDipGain_ * popDuck +
                          thudWave * 0.04f + liftPuffWave * 0.05f + vacTurbulence * 0.10f;

        // ---- Backfire / overrun pops ----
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
            (popEnv_ > 0.001f || popCrackEnv_ > 0.001f) && combustMix_ > 0.05f) {
            popBoomFreqHz_ += (88.0f - popBoomFreqHz_) * (dt * 34.0f);
            popBoomPhase_ += popBoomFreqHz_ * dt;
            if (popBoomPhase_ >= 1.0f) popBoomPhase_ -= std::floor(popBoomPhase_);
            const float boomWave = std::sin(kTwoPi * popBoomPhase_) * popEnv_;

            const float popNoise = nextNoise();
            popLpState1_ += popLpCoef_ * (popNoise - popLpState1_);
            if (!(popLpState1_ == popLpState1_)) popLpState1_ = 0.0f;
            popLpState2_ += popLpCoef_ * (popLpState1_ - popLpState2_);
            if (!(popLpState2_ == popLpState2_)) popLpState2_ = 0.0f;
            const float crackBurst = popLpState2_ * popCrackEnv_ * 1.40f;

            popSmooth_ += 0.28f * (std::min(popEnv_, 1.0f) - popSmooth_);
            const float popGain = 0.20f + 0.72f * smoothedBackfireIntensity_;
            rawPopSignal =
                    fastTanh((boomWave * 0.85f + crackBurst) * 1.15f) * popGain * combustMix_;
        } else {
            popSmooth_ *= popEnvDecay_;
        }
        popSigSmooth_ += popSigSmoothCoef_ * (rawPopSignal - popSigSmooth_);
        preMaster += popSigSmooth_;
        popEnv_ *= popEnvDecay_;
        popCrackEnv_ *= popCrackDecay_;

        // ---- Master DC blocker + clean soft clip ----
        // ---- Dog-ring gearbox engagement clunk ("pah/thunk"), bypasses exhaust DSP ----
        float clunkSig = 0.0f;
        if (clunkEnv_ > 0.001f || clunkNoiseEnv_ > 0.001f) {
            clunkFreqHz_ += (95.0f - clunkFreqHz_) * (dt * 42.0f);
            clunkPhase_ += clunkFreqHz_ * dt;
            if (clunkPhase_ >= 1.0f) clunkPhase_ -= std::floor(clunkPhase_);
            const float clunkBody = std::sin(kTwoPi * clunkPhase_) * clunkEnv_;
            const float cRaw = nextNoise();
            clunkHpState_ = clunkHpCoef_ * (clunkHpState_ + cRaw - clunkHpPrevIn_);
            clunkHpPrevIn_ = cRaw;
            clunkLpState_ += clunkLpCoef_ * (clunkHpState_ - clunkLpState_);
            if (!(clunkLpState_ == clunkLpState_)) clunkLpState_ = 0.0f;
            const float clunkSnap = clunkLpState_ * clunkNoiseEnv_ * 0.72f;
            clunkSig = fastTanh((clunkBody * 0.95f + clunkSnap) * 1.20f) * 0.22f * clunkGain_;
            clunkEnv_ *= clunkEnvDecay_;
            clunkNoiseEnv_ *= clunkNoiseDecay_;
        }

        // Mix gearbox clunk BEFORE masterEarTilt_ so it sits inside the same acoustic body.
        const float tilted = masterEarTilt_.process(preMaster + clunkSig);
        const float dcBlocked = masterDc_.process(tilted);
        const float mixed = fastTanh(dcBlocked * masterMakeupGain_);
        const float outSample = clampf(mixed * smoothedGain_, -1.0f, 1.0f);

        for (int32_t ch = 0; ch < channels; ++ch) {
            interleavedOut[frame * channels + ch] = outSample;
        }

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


