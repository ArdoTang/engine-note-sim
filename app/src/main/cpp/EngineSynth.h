#pragma once

#include <atomic>
#include <cstdint>

#include "ExhaustDsp.h"

// Real-time engine sound synthesizer (zero alloc, lock-free audio thread).
class EngineSynth {
public:
    static constexpr int kMaxCylinders = 6;
    static constexpr int kMaxIgnitionAngles = 6;
    static constexpr int kTelemetryWaveformSize = 512;
    static constexpr int kTelemetrySize = 520;
    static constexpr int kTelemetryWaveformOffset = 8;

    EngineSynth() noexcept;

    void prepare(int32_t sampleRate, int32_t channelCount) noexcept;

    // 23 parameters matching NativeAudioBridge.nativeSetConfig.
    void setConfig(int cylinders, const float* ignitionAnglesDeg, int angleCount,
                   int defaultGear, bool ignitionEnabled, float redlineRpm, float idleRpm,
                   float revResponse, float engineBrakeIntensity, float revLimitFreqHz,
                   float combustionCrispness, float exhaustFlow, float toneThickness,
                   float exhaustFreqHz, float exhaustResonance, float exhaustOpenness,
                   float highRpmHowl, float intakeRoar, float exhaustBass,
                   bool backfireEnabled, float backfireFrequency,
                   float backfireIntensity, float backfireTone,
                   int backfireMaxPops) noexcept;

    void setControls(float throttle, int gear, bool ignitionEnabled,
                     float masterGain) noexcept;

    void render(float* interleavedOut, int32_t numFrames) noexcept;

    void readTelemetry(float* out) const noexcept;

private:
    static constexpr int kControlTickSamples = 16;
    static constexpr int kNumGears = 6;
    static constexpr int kCombustionTableSize = 256;

    struct DcBlocker {
        float prevIn = 0.0f;
        float prevOut = 0.0f;
        float r = 0.996f;

        void prepare(float cutoffHz, float sampleRate) noexcept;
        void reset() noexcept {
            prevIn = 0.0f;
            prevOut = 0.0f;
        }
        inline float process(float x) noexcept {
            float y = x - prevIn + r * prevOut;
            if (!(y == y)) y = 0.0f;
            prevIn = x;
            prevOut = y;
            return y;
        }
    };

    void applyConfigIfChanged() noexcept;
    void updatePhysics(float effThrottle, bool ignitionEnabled) noexcept;
    float torqueFactor(float rpm) const noexcept;
    uint32_t nextLcg() noexcept;
    float nextNoise() noexcept;
    float lookupCombustion(float normPhase) const noexcept;

    // ---- Atomics written by control thread ----
    std::atomic<int> cfgCylinders_{4};
    std::atomic<float> cfgIgnitionAngles_[kMaxIgnitionAngles];
    std::atomic<int> cfgAngleCount_{4};
    std::atomic<int> cfgDefaultGear_{1};
    std::atomic<bool> cfgIgnitionEnabled_{true};
    std::atomic<float> cfgRedlineRpm_{14000.0f};
    std::atomic<float> cfgIdleRpm_{1350.0f};
    std::atomic<float> cfgRevResponse_{0.55f};
    std::atomic<float> cfgEngineBrakeIntensity_{0.50f};
    std::atomic<float> cfgRevLimitFreqHz_{17.0f};
    std::atomic<float> cfgCombustionCrispness_{0.65f};
    std::atomic<float> cfgExhaustFlow_{0.42f};
    std::atomic<float> cfgToneThickness_{0.60f};
    std::atomic<float> cfgExhaustFreqHz_{118.0f};
    std::atomic<float> cfgExhaustResonance_{0.58f};
    std::atomic<float> cfgExhaustOpenness_{0.72f};
    std::atomic<float> cfgHighRpmHowl_{0.72f};
    std::atomic<float> cfgIntakeRoar_{0.55f};
    std::atomic<float> cfgExhaustBass_{0.60f};
    std::atomic<bool> cfgBackfireEnabled_{true};
    std::atomic<float> cfgBackfireFrequency_{0.48f};
    std::atomic<float> cfgBackfireIntensity_{0.45f};
    std::atomic<float> cfgBackfireTone_{0.55f};
    std::atomic<int> cfgBackfireMaxPops_{3};
    std::atomic<uint32_t> configVersion_{0};

    std::atomic<float> ctlThrottle_{0.0f};
    std::atomic<int> ctlGear_{1};
    std::atomic<bool> ctlIgnitionEnabled_{true};
    std::atomic<float> ctlMasterGain_{0.85f};

    std::atomic<float> telemRpm_{0.0f};
    std::atomic<float> telemLoad_{0.0f};
    std::atomic<int> telemGear_{1};
    std::atomic<int> telemRevLimit_{0};
    std::atomic<int> telemBackfire_{0};

    std::atomic<float> waveRing_[kTelemetryWaveformSize];
    std::atomic<uint32_t> waveWriteCount_{0};

    // ---- Audio-thread-only state ----
    int32_t sampleRate_ = 48000;
    int32_t channelCount_ = 2;
    bool prepared_ = false;

    ExhaustDsp exhaust_;
    DcBlocker preExhaustDc_;
    DcBlocker masterDc_;
    Biquad masterEarTilt_;
    float masterEarTiltDb_ = -3.8f;

    uint32_t lastConfigVersion_ = 0xFFFFFFFFu;
    int localCylinders_ = 4;
    float localAngles_[kMaxIgnitionAngles] = {};
    int localAngleCount_ = 0;
    int localDefaultGear_ = 1;
    bool localCfgIgnition_ = true;
    float localRedlineRpm_ = 14000.0f;
    float localIdleRpm_ = 1350.0f;
    float localRevResponse_ = 0.55f;
    float localEngineBrakeIntensity_ = 0.50f;
    float localRevLimitFreqHz_ = 17.0f;
    float localCombustionCrispness_ = 0.65f;
    float localExhaustFlow_ = 0.42f;
    float localToneThickness_ = 0.60f;
    float localExhaustFreqHz_ = 118.0f;
    float localExhaustResonance_ = 0.58f;
    float localExhaustOpenness_ = 0.72f;
    float localHighRpmHowl_ = 0.72f;
    float localIntakeRoar_ = 0.55f;
    float localExhaustBass_ = 0.60f;
    bool localBackfireEnabled_ = true;
    float localBackfireFrequency_ = 0.48f;
    float localBackfireIntensity_ = 0.45f;
    float localBackfireTone_ = 0.55f;
    int localBackfireMaxPops_ = 3;

    float throttleTarget_ = 0.0f;
    float masterGainTarget_ = 0.85f;
    float smoothedThrottle_ = 0.0f;
    float smoothedGain_ = 0.85f;
    float smoothedRevResponse_ = 0.55f;
    float smoothedEngineBrake_ = 0.50f;
    float smoothedRevLimitFreqHz_ = 17.0f;
    float smoothedCombustionCrispness_ = 0.65f;
    float smoothedExhaustFlow_ = 0.42f;
    float smoothedToneThickness_ = 0.60f;
    float smoothedHighRpmHowl_ = 0.72f;
    float smoothedIntakeRoar_ = 0.55f;
    float smoothedExhaustBass_ = 0.60f;
    float smoothedBackfireFreq_ = 0.48f;
    float smoothedBackfireIntensity_ = 0.45f;
    float smoothedBackfireTone_ = 0.55f;
    float throttleSmoothCoef_ = 0.001f;
    float gainSmoothCoef_ = 0.001f;
    float paramSmoothCoef_ = 0.001f;

    // Anti-pop transition smoothers.
    float sparkGateSmooth_ = 1.0f;
    float sparkGateSmoothCoef_ = 0.02f;
    float combustMix_ = 1.0f;
    float combustMixCoef_ = 0.005f;
    float motoringMix_ = 1.0f;
    float motoringMixCoef_ = 0.005f;
    float popSigSmooth_ = 0.0f;
    float popSigSmoothCoef_ = 0.05f;

    // Physics & auto downshift blip.
    float rpm_ = 1350.0f;
    float speedMps_ = 0.0f;
    int gear_ = 1;
    int prevGear_ = 1;
    float shiftBlendTimer_ = 0.0f;
    bool clutchLocked_ = false;
    bool lastShiftWasDownshift_ = false;
    float shiftTargetRpm_ = 0.0f;
    float shiftTargetTimer_ = 0.0f;
    float clutchCutTimer_ = 0.0f;
    float clutchCutDuration_ = 0.050f;
    float shiftDipGain_ = 1.0f;
    float autoBlipTimer_ = 0.0f;
    float autoBlipDuration_ = 0.12f;
    float autoBlipPeak_ = 0.72f;
    float upshiftDipTimer_ = 0.0f;
    float upshiftRecoveryTarget_ = 0.0f;
    float upshiftRecoveryRate_ = 1.0f;

    bool revLimitActive_ = false;
    bool revLimitGateOpen_ = true;
    bool prevRevLimitGateOpen_ = true;
    float revLimitPhase_ = 0.0f;
    float mechOverRevTimer_ = 0.0f;
    int overRevPopsLeft_ = 0;
    float overRevPopCooldown_ = 0.0f;
    int backfireUiHoldSamples_ = 0;
    float blockLpState_ = 0.0f;
    float blockLpCoef_ = 0.03f;
    float motoringLpState_ = 0.0f;
    float motoringLpCoef_ = 0.05f;
    float turbLpState_ = 0.0f;
    int controlCounter_ = 0;

    // Crank & per-cylinder excitation state.
    double crankAngle_ = 0.0;
    float cylJitter_[kMaxCylinders]{1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
    float cylAsym_[8]{1.07f, 0.93f, 1.04f, 0.96f, 1.05f, 0.94f, 1.02f, 0.98f};
    float combustionTable_[kCombustionTableSize]{};

    float ignitionFast_ = 0.0f;
    float ignitionSlow_ = 0.0f;
    float ignitionSmooth_ = 0.0f;
    float ignitionAttackCoef_ = 0.08f;
    float pulseJitterDecay_ = 1.0f;

    float thumpPhase_ = 0.0f;
    float thumpEnv_ = 0.0f;
    float thumpFreqHz_ = 110.0f;

    // Bandpass noise layers (tamed for clean multi-cylinder tone).
    float crackEnv_ = 0.0f;
    float crackHpPrevIn_ = 0.0f;
    float crackHpState_ = 0.0f;
    float crackHpCoef_ = 0.93f;
    float crackLpState_ = 0.0f;
    float crackLpCoef_ = 0.35f;

    float flowHpPrevIn_ = 0.0f;
    float flowHpState_ = 0.0f;
    float flowHpCoef_ = 0.92f;
    float flowLpState_ = 0.0f;
    float flowLpCoef_ = 0.28f;
    float flowPulseEnv_ = 0.0f;

    float intakeHpPrevIn_ = 0.0f;
    float intakeHpState_ = 0.0f;
    float intakeHpCoef_ = 0.88f;
    float intakeLpState_ = 0.0f;
    float intakeLpCoef_ = 0.30f;
    Biquad intakeHelmholtz_;
    Biquad intakeFormant_;
    float intakeThrottlePrev_ = -1.0f;
    float intakeRpmPrev_ = -1.0f;

    float crankSinePhase_ = 0.0f;
    float subOctavePhase_ = 0.0f;

    // Backfire / overrun pops.
    float popEnv_ = 0.0f;
    float popEnvDecay_ = 0.997f;
    float popCrackEnv_ = 0.0f;
    float popCrackDecay_ = 0.990f;
    float popBoomPhase_ = 0.0f;
    float popBoomFreqHz_ = 135.0f;
    float popLpState1_ = 0.0f;
    float popLpState2_ = 0.0f;
    float popLpCoef_ = 0.08f;
    float popSmooth_ = 0.0f;
    int popHoldSamples_ = 0;
    int popHoldTarget_ = 0;
    int multiPopDelay_ = 0;
    int multiPopCount_ = 0;

    // DFCO / overrun acoustics (audio-thread only).
    bool dfcoActive_ = false;
    float dfcoDelayTimer_ = 0.0f;
    float dfcoMix_ = 0.0f;
    float dfcoAttackCoef_ = 0.002f;
    float dfcoReleaseCoef_ = 0.0007f;
    float prevRenderThrottle_ = 0.0f;
    float liftLoadMemory_ = 0.0f;
    float liftLoadMemoryDecay_ = 0.99995f;
    bool liftOffLatched_ = false;
    float liftThudEnv_ = 0.0f;
    float liftThudPhase_ = 0.0f;
    float liftThudFreqHz_ = 86.0f;
    float liftThudDecay_ = 0.9998f;
    float liftThudCooldown_ = 0.0f;
    float liftThudPuffEnv_ = 0.0f;
    float liftThudPuffDecay_ = 0.9994f;
    float liftPuffHpPrevIn_ = 0.0f;
    float liftPuffHpState_ = 0.0f;
    float liftPuffHpCoef_ = 0.97f;
    float liftPuffLpState_ = 0.0f;
    float liftPuffLpCoef_ = 0.08f;
    float vacHpPrevIn_ = 0.0f;
    float vacHpState_ = 0.0f;
    float vacHpCoef_ = 0.97f;
    float vacLpState_ = 0.0f;
    float vacLp2State_ = 0.0f;
    float vacLpCoef_ = 0.13f;
    float vacPulseSmooth_ = 0.0f;
    float vacPulseSmoothCoef_ = 0.002f;

    // Straight-through absorptive canister boom (deterministic firing-pulse resonator, zero wind floor).
    float canisterPhase_ = 0.0f;
    float canisterEnv_ = 0.0f;
    float canisterFreqHz_ = 112.0f;
    float canisterGritLp_ = 0.0f;
    float canisterPunchPhase_ = 0.0f;
    float canisterPunchEnv_ = 0.0f;
    float canisterPunchFreqHz_ = 240.0f;

    // Gearbox dog-ring engagement clunk ("pah/thunk", strongest on N->1).
    float clunkEnv_ = 0.0f;
    float clunkEnvDecay_ = 0.9990f;
    float clunkPhase_ = 0.0f;
    float clunkFreqHz_ = 155.0f;
    float clunkNoiseEnv_ = 0.0f;
    float clunkNoiseDecay_ = 0.995f;
    float clunkHpPrevIn_ = 0.0f;
    float clunkHpState_ = 0.0f;
    float clunkHpCoef_ = 0.85f;
    float clunkLpState_ = 0.0f;
    float clunkLpCoef_ = 0.34f;
    float clunkGain_ = 1.0f;

    uint32_t lcgState_ = 0x12345678u;
    float masterMakeupGain_ = 1.80f;

    int32_t decimateStride_ = 6;
    int32_t decimateCounter_ = 0;
    float decimateAccum_ = 0.0f;
    uint32_t localWaveWrite_ = 0;
};


