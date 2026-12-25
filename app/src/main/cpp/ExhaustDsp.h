#pragma once

#include <cstdint>
#include <vector>

// Fast, bounded soft-clip approximation. Input clamped to avoid blow-up.
inline float fastTanh(float x) noexcept {
    if (x > 3.0f) x = 3.0f;
    else if (x < -3.0f) x = -3.0f;
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

// Parallel feedback comb exhaust resonator.
// All delay buffers are allocated in prepare(); process() is allocation-free,
// lock-free and bounded.
class ExhaustDsp {
public:
    static constexpr int kNumCombs = 2;

    ExhaustDsp() = default;

    // Control thread, before stream starts. Allocates delay lines.
    void prepare(int32_t sampleRate) noexcept;

    // Audio-thread safe (no allocation). Selects preset target parameters and
    // resets resonance delay lengths.
    void setPreset(int exhaustType) noexcept;

    // Audio thread: one mono sample in, resonant soft-clipped exhaust out.
    float process(float in) noexcept;

    void reset() noexcept;

    float popFactor() const noexcept { return popFactor_; }

private:
    struct Comb {
        std::vector<float> buffer;
        int32_t writeIdx = 0;
        int32_t delaySamples = 1;
        float lpState = 0.0f;
    };

    int32_t sampleRate_ = 48000;
    int32_t bufSize_ = 0;
    Comb combs_[kNumCombs];

    // Targets set by setPreset() (audio thread).
    float targetFreq_ = 95.0f;
    float targetFeedback_ = 0.70f;
    float targetDampCoef_ = 0.4f;
    float targetGain_ = 0.9f;
    float popFactor_ = 0.25f;

    // Smoothed values used by process().
    float feedback_ = 0.70f;
    float dampCoef_ = 0.4f;
    float gain_ = 0.9f;
    float smoothCoef_ = 0.005f;
    bool updated_ = false;

    void applyDelayLengths() noexcept;
};
