#pragma once

#include <cstdint>
#include <vector>

inline float fastTanh(float x) noexcept {
    if (x > 3.0f) x = 3.0f;
    else if (x < -3.0f) x = -3.0f;
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

inline float warmExhaustShape(float x, float bias = 0.18f) noexcept {
    const float absX = x < 0.0f ? -x : x;
    const float asym = x + (bias * x * x) / (1.0f + absX);
    return fastTanh(asym);
}

// 2nd-order RBJ Biquad filter (Direct Form II Transposed), -12 dB/oct.
struct Biquad {
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
    float a1 = 0.0f, a2 = 0.0f;
    float s1 = 0.0f, s2 = 0.0f;

    void reset() noexcept { s1 = 0.0f; s2 = 0.0f; }

    inline float process(float x) noexcept {
        float y = b0 * x + s1;
        s1 = b1 * x - a1 * y + s2;
        s2 = b2 * x - a2 * y;
        if (!(y == y) || !(s1 == s1) || !(s2 == s2)) {
            y = 0.0f; s1 = 0.0f; s2 = 0.0f;
        }
        return y;
    }

    void setLowPass(float hz, float q, float sr) noexcept;
    void setLowShelf(float hz, float gainDb, float slope, float sr) noexcept;
    void setHighShelf(float hz, float gainDb, float slope, float sr) noexcept;
    void setPeaking(float hz, float q, float gainDb, float sr) noexcept;
};

// Exhaust waveguide resonator:
// - 4-tube prime-ratio coupled waveguide with dynamic exhaust-gas temp scaling
// - Exhaust valve boundary modulation (open vents energy, closed reflects)
// - Separated Biquad formant bank (header EQ, phone-audible low-mid bass,
//   chest roar, dynamic high-RPM howl, tilt shelf, and 2-pole openness LP)
class ExhaustDsp {
public:
    static constexpr int kNumCombs = 4;

    ExhaustDsp() = default;

    void prepare(int32_t sampleRate) noexcept;

    void setParams(float freqHz, float resonance, float openness, int cylinders,
                   float howl = 0.72f, float bass = 0.60f, float rpmNorm = 0.0f,
                   float thickness = 0.60f, float throttle = 0.0f,
                   float overrun = 0.0f, float rpm = 0.0f) noexcept;

    float process(float in, float valveOpen = 0.0f) noexcept;

    void reset() noexcept;

    float dryMix() const noexcept { return dryMix_; }
    float wetMix() const noexcept { return wetMix_; }

private:
    struct Comb {
        std::vector<float> buffer;
        int32_t writeIdx = 0;
        float delaySamples = 1.0f;
        float lpState = 0.0f;
    };

    int32_t sampleRate_ = 48000;
    int32_t bufSize_ = 0;
    Comb combs_[kNumCombs];

    Biquad headerEq_;
    Biquad bodyShelf_;
    Biquad chestPeak_;
    Biquad howlPeak_;
    Biquad tiltShelf_;
    Biquad pipeLp_;

    float currentEffectiveFreq_ = -1.0f;
    float trackedFreq_ = -1.0f;

    float targetFreq_ = 118.0f;
    float targetFeedback_ = 0.42f;
    float targetDampCoef_ = 0.16f;
    float targetGain_ = 1.05f;
    float targetDryMix_ = 0.35f;
    float targetWetMix_ = 0.72f;

    float feedback_ = 0.42f;
    float dampCoef_ = 0.16f;
    float gain_ = 1.05f;
    float dryMix_ = 0.35f;
    float wetMix_ = 0.72f;
    float overrun_ = 0.0f;
    float lastTubeSum_ = 0.0f;

    float smoothCoef_ = 0.005f;
    bool updated_ = false;

    void applyDelayLengths(float effFreqHz) noexcept;
};


