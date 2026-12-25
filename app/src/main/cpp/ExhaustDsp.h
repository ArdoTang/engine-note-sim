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

// Bounded asymmetric soft-shaper producing warm even harmonics (2nd, 4th, 6th)
// typical of real four-stroke exhaust pressure waves. Always pair with DC blocker.
inline float warmExhaustShape(float x, float bias = 0.22f) noexcept {
    const float absX = x < 0.0f ? -x : x;
    const float asym = x + (bias * x * x) / (1.0f + absX);
    return fastTanh(asym);
}

// 2nd-order RBJ Biquad filter (Direct Form II Transposed), -12 dB/oct.
// Allocation-free, lock-free, NaN-guarded.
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
    void setPeaking(float hz, float q, float gainDb, float sr) noexcept;
};

// Upgraded sportbike exhaust resonator:
// - Parallel feedback comb filters (header + muffler cavity resonance)
// - Bounded even-harmonic asymmetric saturation (warm meaty 4-stroke body)
// - 2nd-order Biquad Formant Bank (-12 dB/oct):
//     1. Header diameter Peaking EQ (55..200 Hz fundamental x 2.0)
//     2. Muffler body Low-Shelf (deep 1000cc bass weight)
//     3. Dynamic high-RPM metallic Howl Peaking EQ (950..2600 Hz)
//     4. 2nd-order Openness Low-Pass (baffled stock <-> straight-through)
class ExhaustDsp {
public:
    static constexpr int kNumCombs = 4;

    ExhaustDsp() = default;

    void prepare(int32_t sampleRate) noexcept;

    void setParams(float freqHz, float resonance, float openness, int cylinders,
                   float howl = 0.72f, float bass = 0.60f, float rpmNorm = 0.0f) noexcept;

    float process(float in, float valveOpen = 0.0f) noexcept;

    void reset() noexcept;

    float dryMix() const noexcept { return dryMix_; }
    float wetMix() const noexcept { return wetMix_; }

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

    Biquad headerEq_;
    Biquad bodyShelf_;
    Biquad chestPeak_;
    Biquad howlPeak_;
    Biquad pipeLp_;

    float currentFreqHz_ = -1.0f;

    float targetFreq_ = 118.0f;
    float targetFeedback_ = 0.45f;
    float targetDampCoef_ = 0.16f;
    float targetGain_ = 1.05f;
    float targetDryMix_ = 0.35f;
    float targetWetMix_ = 0.72f;

    float feedback_ = 0.45f;
    float dampCoef_ = 0.16f;
    float gain_ = 1.05f;
    float dryMix_ = 0.35f;
    float wetMix_ = 0.72f;

    float smoothCoef_ = 0.005f;
    bool updated_ = false;

    void applyDelayLengths() noexcept;
};
