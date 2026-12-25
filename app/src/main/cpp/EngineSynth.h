#pragma once

#include <atomic>
#include <cstdint>

#include "ExhaustDsp.h"

// Real-time engine sound synthesizer.
// Control thread: prepare / setConfig / setControls / readTelemetry.
// Audio thread: render (zero allocation, zero locks, zero logging).
class EngineSynth {
public:
    static constexpr int kMaxCylinders = 6;
    static constexpr int kMaxIgnitionAngles = 6;
    static constexpr int kTelemetryWaveformSize = 512;
    static constexpr int kTelemetrySize = 520;
    static constexpr int kTelemetryWaveformOffset = 8;

    EngineSynth() noexcept;

    // Control thread, before starting the audio stream. Allocates all buffers.
    void prepare(int32_t sampleRate, int32_t channelCount) noexcept;

    // Control thread (23 parameters matching NativeAudioBridge.nativeSetConfig).
    void setConfig(int cylinders, const float* ignitionAnglesDeg, int angleCount,
                   int defaultGear, bool ignitionEnabled, float redlineRpm, float idleRpm,
                   float revResponse, float engineBrakeIntensity, float revLimitFreqHz,
                   float combustionCrispness, float exhaustFlow, float toneThickness,
                   float exhaustFreqHz, float exhaustResonance, float exhaustOpenness,
                   float highRpmHowl, float intakeRoar, float exhaustBass,
                   bool backfireEnabled, float backfireFrequency,
                   float backfireIntensity, float backfireTone,
                   int backfireMaxPops) noexcept;

    // Control thread (downshift auto-blip runs internally when throttle is closed).
    void setControls(float throttle, int gear, bool ignitionEnabled,
                     float masterGain) noexcept;

    // Audio thread.
    void render(float* interleavedOut, int32_t numFrames) noexcept;

    // Control thread (lock-free snapshot).
    void readTelemetry(float* out) const noexcept;

private:
    static constexpr int kControlTickSamples = 16;
    static constexpr int kNumGears = 6;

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

    // Telemetry snapshot atomics.
    std::atomic<float> telemRpm_{0.0f};
    std::atomic<float> telemLoad_{0.0f};
    std::atomic<int> telemGear_{1};
    std::atomic<int> telemRevLimit_{0};
    std::atomic<int> telemBackfire_{0};

    // Lock-free decimated waveform ring.
    std::atomic<float> waveRing_[kTelemetryWaveformSize];
    std::atomic<uint32_t> waveWriteCount_{0};

    // ---- Audio-thread-only state ----
    int32_t sampleRate_ = 48000;
    int32_t channelCount_ = 2;
    bool prepared_ = false;

    ExhaustDsp exhaust_;
    DcBlocker preExhaustDc_;
    DcBlocker masterDc_;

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

    // Smoothed control & tuning values.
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
    float ignitionMix_ = 1.0f;
    float ignitionMixCoef_ = 0.005f;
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
    float autoBlipTimer_ = 0.0f;
    float autoBlipDuration_ = 0.12f;
    float autoBlipPeak_ = 0.72f;
    float upshiftDipTimer_ = 0.0f;
    float upshiftRecoveryTarget_ = 0.0f;
    float upshiftRecoveryRate_ = 1.0f;

    // Periodic rev limiter gate ("da-da-da" fuel cut).
    bool revLimitActive_ = false;
    bool revLimitGateOpen_ = true;
    bool prevRevLimitGateOpen_ = true;
    float revLimitPhase_ = 0.0f;
    float mechOverRevTimer_ = 0.0f;
    int overRevPopsLeft_ = 0;
    float overRevPopCooldown_ = 0.0f;
    int backfireUiHoldSamples_ = 0;
    float blockLpState_ = 0.0f;
    float turbLpState_ = 0.0f;
    int controlCounter_ = 0;

    // Crank / bipolar multi-layer combustion excitation.
    double crankAngle_ = 0.0;
    float ignitionFast_ = 0.0f;
    float ignitionSlow_ = 0.0f;
    float ignitionSmooth_ = 0.0f;
    float ignitionAttackCoef_ = 0.08f;
    float pulseJitterDecay_ = 1.0f;
    float lastPulseAmp_ = 1.0f;

    // Low-mid physical cylinder thump oscillator (re-triggered on every spark).
    float thumpPhase_ = 0.0f;
    float thumpEnv_ = 0.0f;
    float thumpFreqHz_ = 115.0f;

    // Combustion crack transient (bandpass noise burst per spark).
    float crackEnv_ = 0.0f;
    float crackDecay_ = 0.99f;
    float crackHpPrevIn_ = 0.0f;
    float crackHpState_ = 0.0f;
    float crackHpCoef_ = 0.93f;
    float crackLpState_ = 0.0f;
    float crackLpCoef_ = 0.35f;

    // Pulse-modulated exhaust gas flow noise (prevents steady radio-static hiss).
    float flowHpPrevIn_ = 0.0f;
    float flowHpState_ = 0.0f;
    float flowHpCoef_ = 0.92f;
    float flowLpState_ = 0.0f;
    float flowLpCoef_ = 0.28f;
    float flowPulseEnv_ = 0.0f;

    // Throttle-dependent airbox intake roar (~900-2800 Hz bandpass).
    float intakeHpPrevIn_ = 0.0f;
    float intakeHpState_ = 0.0f;
    float intakeHpCoef_ = 0.88f;
    float intakeLpState_ = 0.0f;
    float intakeLpCoef_ = 0.30f;

    // Harmonic oscillators (scaled down strongly on 1-2 cyl).
    static constexpr int kCombustionTableSize = 256;
    float combustionTable_[kCombustionTableSize]{};
    int fireIndex_ = 0;
    float cylAsym_[8]{1.06f, 0.94f, 1.03f, 0.97f, 1.04f, 0.95f, 1.02f, 0.98f};
    float firingPhase_ = 0.0f;
    float crankSinePhase_ = 0.0f;
    float subOctavePhase_ = 0.0f;

    // Backfire / overrun pops (concussive boom + crack; bypasses comb filter).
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

    uint32_t lcgState_ = 0x12345678u;
    float masterLpState_ = 0.0f;
    float masterLpCoef_ = 0.35f;
    float masterMakeupGain_ = 1.45f;

    // Telemetry waveform decimation.
    int32_t decimateStride_ = 6;
    int32_t decimateCounter_ = 0;
    float decimateAccum_ = 0.0f;
    uint32_t localWaveWrite_ = 0;
};
