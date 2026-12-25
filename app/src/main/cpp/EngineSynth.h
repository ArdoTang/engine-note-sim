#pragma once

#include <atomic>
#include <cstdint>

#include "ExhaustDsp.h"

// Real-time engine sound synthesizer.
// Control thread: prepare / setConfig / setControls / readTelemetry.
// Audio thread: render (zero allocation, zero locks, zero logging).
class EngineSynth {
public:
    static constexpr int kMaxCylinders = 12;
    static constexpr int kMaxIgnitionAngles = 12;
    static constexpr int kTelemetryWaveformSize = 512;
    static constexpr int kTelemetrySize = 520;
    static constexpr int kTelemetryWaveformOffset = 8;

    EngineSynth() noexcept;

    // Control thread, before starting the audio stream. Allocates all buffers.
    void prepare(int32_t sampleRate, int32_t channelCount) noexcept;

    // Control thread.
    void setConfig(int cylinders, bool twoStroke, const float* ignitionAnglesDeg,
                   int angleCount, int exhaustType, int defaultGear,
                   bool ignitionEnabled, float redlineRpm) noexcept;

    // Control thread.
    void setControls(float throttle, int gear, bool ignitionEnabled,
                     float masterGain, bool blip) noexcept;

    // Audio thread.
    void render(float* interleavedOut, int32_t numFrames) noexcept;

    // Control thread (lock-free snapshot).
    void readTelemetry(float* out) const noexcept;

private:
    static constexpr int kControlTickSamples = 16;
    static constexpr int kNumGears = 6;

    void applyConfigIfChanged() noexcept;
    void updatePhysics(float effThrottle, bool ignitionEnabled) noexcept;
    float torqueFactor(float rpm) const noexcept;
    uint32_t nextLcg() noexcept;

    // ---- Atomics written by control thread ----
    std::atomic<int> cfgCylinders_{4};
    std::atomic<bool> cfgTwoStroke_{false};
    std::atomic<float> cfgIgnitionAngles_[kMaxIgnitionAngles];
    std::atomic<int> cfgAngleCount_{4};
    std::atomic<int> cfgExhaustType_{0};
    std::atomic<int> cfgDefaultGear_{0};
    std::atomic<bool> cfgIgnitionEnabled_{true};
    std::atomic<float> cfgRedlineRpm_{7500.0f};
    std::atomic<uint32_t> configVersion_{0};

    std::atomic<float> ctlThrottle_{0.0f};
    std::atomic<int> ctlGear_{0};
    std::atomic<bool> ctlIgnitionEnabled_{true};
    std::atomic<float> ctlMasterGain_{0.8f};
    std::atomic<bool> ctlBlip_{false};

    // Telemetry snapshot atomics.
    std::atomic<float> telemRpm_{0.0f};
    std::atomic<float> telemLoad_{0.0f};
    std::atomic<int> telemGear_{0};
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

    uint32_t lastConfigVersion_ = 0xFFFFFFFFu;
    int localCylinders_ = 4;
    bool localTwoStroke_ = false;
    float localAngles_[kMaxIgnitionAngles] = {};
    int localAngleCount_ = 0;
    int localDefaultGear_ = 0;
    bool localCfgIgnition_ = true;
    float localRedlineRpm_ = 7500.0f;

    // Smoothed control values.
    float throttleTarget_ = 0.0f;
    float masterGainTarget_ = 0.8f;
    bool blipTarget_ = false;
    float smoothedThrottle_ = 0.0f;
    float smoothedGain_ = 0.8f;
    float smoothedBlip_ = 0.0f;
    float throttleSmoothCoef_ = 0.001f;
    float gainSmoothCoef_ = 0.001f;
    float blipSmoothCoef_ = 0.005f;

    // Physics.
    float rpm_ = 900.0f;
    float speedMps_ = 0.0f;
    int gear_ = 0;
    float fuelCut_ = 0.0f;  // 0/1 hysteresis state
    bool fuelCutActive_ = false;
    int controlCounter_ = 0;

    // Crank / ignition.
    double crankAngle_ = 0.0;
    float ignitionEnv_ = 0.0f;
    float ignitionEnvDecay_ = 0.999f;
    float firingPhase_ = 0.0f;
    float crankSinePhase_ = 0.0f;
    float popEnv_ = 0.0f;
    float popEnvDecay_ = 0.997f;
    int popHoldSamples_ = 0;
    int popHoldTarget_ = 0;
    int multiPopDelay_ = 0;
    int multiPopCount_ = 0;
    uint32_t lcgState_ = 0x12345678u;
    float fireNoise_ = 0.0f;

    // Telemetry waveform decimation.
    int32_t decimateStride_ = 6;
    int32_t decimateCounter_ = 0;
    float decimateAccum_ = 0.0f;
    uint32_t localWaveWrite_ = 0;
};
