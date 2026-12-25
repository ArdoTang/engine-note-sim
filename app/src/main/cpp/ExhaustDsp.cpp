#include "ExhaustDsp.h"

#include <algorithm>
#include <cmath>

namespace {
    constexpr float kTwoPi = 6.28318530717958647692f;
    constexpr float kCombDetune = 1.34f;
    constexpr int32_t kMaxDelaySamples = 16384;
    constexpr int32_t kMinDelaySamples = 8;
    constexpr float kMaxFeedback = 0.87f;

    inline float clampf(float v, float lo, float hi) noexcept {
        return v < lo ? lo : (v > hi ? hi : v);
    }

    inline int clampi(int v, int lo, int hi) noexcept {
        return v < lo ? lo : (v > hi ? hi : v);
    }

    inline float onePoleCoef(float hz, float sr) noexcept {
        if (hz <= 0.0f || sr <= 0.0f) return 0.0f;
        float a = 1.0f - std::exp(-kTwoPi * hz / sr);
        return clampf(a, 0.0f, 1.0f);
    }
}  // namespace

void Biquad::setLowPass(float hz, float q, float sr) noexcept {
    const float safeSr = sr > 1.0f ? sr : 48000.0f;
    const float fc = clampf(hz, 20.0f, safeSr * 0.45f);
    const float qq = std::max(q, 0.3f);
    const float w0 = kTwoPi * fc / safeSr;
    const float cosW0 = std::cos(w0);
    const float alpha = std::sin(w0) / (2.0f * qq);
    const float invA0 = 1.0f / (1.0f + alpha);
    b0 = ((1.0f - cosW0) * 0.5f) * invA0;
    b1 = (1.0f - cosW0) * invA0;
    b2 = b0;
    a1 = (-2.0f * cosW0) * invA0;
    a2 = (1.0f - alpha) * invA0;
}

void Biquad::setLowShelf(float hz, float gainDb, float slope, float sr) noexcept {
    const float safeSr = sr > 1.0f ? sr : 48000.0f;
    const float fc = clampf(hz, 25.0f, safeSr * 0.45f);
    const float A = std::pow(10.0f, clampf(gainDb, -18.0f, 18.0f) / 40.0f);
    const float w0 = kTwoPi * fc / safeSr;
    const float cosW0 = std::cos(w0);
    const float sinW0 = std::sin(w0);
    const float S = clampf(slope, 0.25f, 1.5f);
    const float alpha = sinW0 * 0.5f * std::sqrt(std::max(0.0f, (A + 1.0f / A) * (1.0f / S - 1.0f) + 2.0f));
    const float twoSqrtAAlpha = 2.0f * std::sqrt(A) * alpha;
    const float a0 = (A + 1.0f) + (A - 1.0f) * cosW0 + twoSqrtAAlpha;
    const float invA0 = 1.0f / std::max(a0, 1e-6f);
    b0 = A * ((A + 1.0f) - (A - 1.0f) * cosW0 + twoSqrtAAlpha) * invA0;
    b1 = 2.0f * A * ((A - 1.0f) - (A + 1.0f) * cosW0) * invA0;
    b2 = A * ((A + 1.0f) - (A - 1.0f) * cosW0 - twoSqrtAAlpha) * invA0;
    a1 = -2.0f * ((A - 1.0f) + (A + 1.0f) * cosW0) * invA0;
    a2 = ((A + 1.0f) + (A - 1.0f) * cosW0 - twoSqrtAAlpha) * invA0;
}

void Biquad::setPeaking(float hz, float q, float gainDb, float sr) noexcept {
    const float safeSr = sr > 1.0f ? sr : 48000.0f;
    const float fc = clampf(hz, 30.0f, safeSr * 0.45f);
    const float qq = std::max(q, 0.3f);
    const float A = std::pow(10.0f, clampf(gainDb, -18.0f, 18.0f) / 40.0f);
    const float w0 = kTwoPi * fc / safeSr;
    const float cosW0 = std::cos(w0);
    const float alpha = std::sin(w0) / (2.0f * qq);
    const float a0 = 1.0f + alpha / A;
    const float invA0 = 1.0f / std::max(a0, 1e-6f);
    b0 = (1.0f + alpha * A) * invA0;
    b1 = (-2.0f * cosW0) * invA0;
    b2 = (1.0f - alpha * A) * invA0;
    a1 = b1;
    a2 = (1.0f - alpha / A) * invA0;
}

void ExhaustDsp::prepare(int32_t sampleRate) noexcept {
    sampleRate_ = sampleRate > 0 ? sampleRate : 48000;

    const float seconds = std::max(0.06f, 4.0f / 45.0f);
    int32_t size = static_cast<int32_t>(seconds * static_cast<float>(sampleRate_)) + 4;
    size = std::min(std::max(size, 256), kMaxDelaySamples);
    bufSize_ = size;

    for (int c = 0; c < kNumCombs; ++c) {
        combs_[c].buffer.assign(static_cast<size_t>(bufSize_), 0.0f);
        combs_[c].writeIdx = 0;
        combs_[c].lpState = 0.0f;
        combs_[c].delaySamples = kMinDelaySamples;
    }

    headerEq_.reset();
    bodyShelf_.reset();
    chestPeak_.reset();
    howlPeak_.reset();
    pipeLp_.reset();

    smoothCoef_ = 1.0f - std::exp(-1.0f / (0.018f * static_cast<float>(sampleRate_)));
    smoothCoef_ = clampf(smoothCoef_, 0.0f, 1.0f);

    currentFreqHz_ = -1.0f;
    updated_ = false;

    setParams(118.0f, 0.58f, 0.72f, 4, 0.72f, 0.60f, 0.0f);
}

void ExhaustDsp::setParams(float freqHz, float resonance, float openness, int cylinders,
                           float howl, float bass, float rpmNorm) noexcept {
    const float f = clampf(freqHz, 55.0f, 200.0f);
    const float r = clampf(resonance, 0.0f, 1.0f);
    const float o = clampf(openness, 0.0f, 1.0f);
    const float h = clampf(howl, 0.0f, 1.0f);
    const float b = clampf(bass, 0.0f, 1.0f);
    const float rn = clampf(rpmNorm, 0.0f, 1.0f);
    const int cyl = clampi(cylinders, 1, 6);
    const float sr = static_cast<float>(sampleRate_);

    float cylFbScale = 1.0f;
    float cylWetScale = 1.0f;
    float cylDryBoost = 0.0f;
    float cylHowlScale = 1.0f;
    if (cyl == 1) {
        cylFbScale = 0.30f;
        cylWetScale = 0.48f;
        cylDryBoost = 0.28f;
        cylHowlScale = 0.65f;
    } else if (cyl == 2) {
        cylFbScale = 0.58f;
        cylWetScale = 0.70f;
        cylDryBoost = 0.14f;
        cylHowlScale = 0.80f;
    } else if (cyl == 3) {
        cylFbScale = 0.82f;
        cylWetScale = 0.88f;
        cylDryBoost = 0.06f;
        cylHowlScale = 0.94f;
    }

    const float baseFb = 0.04f + r * 0.83f;
    targetFreq_ = f;
    targetFeedback_ = clampf(baseFb * cylFbScale, 0.0f, kMaxFeedback);

    const float loopLpHz = 360.0f * std::pow(6800.0f / 360.0f, clampf(o * 0.88f + rn * 0.14f, 0.0f, 1.0f));
    targetDampCoef_ = std::max(onePoleCoef(loopLpHz, sr), 0.012f);

    targetGain_ = 0.65f + o * 0.82f;
    targetWetMix_ = clampf((0.28f + r * 0.64f) * cylWetScale, 0.14f, 0.92f);
    targetDryMix_ = clampf((0.76f - r * 0.32f) + cylDryBoost * 0.30f, 0.26f, 0.88f);

    // 2nd-order Biquad Formant Bank (-12 dB/oct):
    // 1. Header pipe diameter peaking EQ (55..200 Hz -> 110..400 Hz center, obvious tonal shift).
    headerEq_.setPeaking(f * 2.0f, 1.85f, 7.5f, sr);

    // 2. Muffler body Low-Shelf for thick, meaty 4-stroke low-end weight.
    const float shelfDb = -2.5f + b * 13.0f - rn * 1.5f;
    bodyShelf_.setLowShelf(f * 1.15f, shelfDb, 0.85f, sr);

    // 2b. Airbox / mid-pipe chest roar peaking EQ (420..620 Hz) for thick real-engine body.
    const float chestFreq = 420.0f + 200.0f * rn;
    const float chestDb = 2.5f + b * 4.5f;
    chestPeak_.setPeaking(chestFreq, 1.15f, chestDb, sr);

    // 3. Dynamic metallic high-RPM howl peaking EQ (GSX-R scream).
    const float howlFreq = 950.0f + 1650.0f * rn;
    const float howlDb = (h * cylHowlScale) * (3.0f + 9.5f * rn * rn + 2.5f * rn);
    howlPeak_.setPeaking(howlFreq, 1.65f, howlDb, sr);

    // 4. 2nd-order Openness Low-Pass (baffled stock 380 Hz <-> open straight pipe 7600 Hz).
    const float pipeLpHz = 380.0f * std::pow(7600.0f / 380.0f, clampf(o * 0.90f + rn * 0.12f, 0.0f, 1.0f));
    pipeLp_.setLowPass(pipeLpHz, 0.78f, sr);

    if (!updated_) {
        feedback_ = targetFeedback_;
        dampCoef_ = targetDampCoef_;
        gain_ = targetGain_;
        dryMix_ = targetDryMix_;
        wetMix_ = targetWetMix_;
        updated_ = true;
    }

    if (currentFreqHz_ < 0.0f || std::fabs(f - currentFreqHz_) > 0.25f) {
        currentFreqHz_ = f;
        applyDelayLengths();
    }
}

void ExhaustDsp::applyDelayLengths() noexcept {
    if (bufSize_ <= 0) return;
    const float sr = static_cast<float>(sampleRate_);
    const float baseDelay = sr / std::max(targetFreq_, 20.0f);
    const int32_t maxDelay = bufSize_ - 2;
    // Prime/non-integer ratio waveguides modeling header, collector, mid-chamber, and tailpipe.
    static constexpr float kTubeRatios[kNumCombs] = {1.0f, 1.37f, 1.79f, 2.23f};
    for (int c = 0; c < kNumCombs; ++c) {
        int32_t d = static_cast<int32_t>(baseDelay * kTubeRatios[c]);
        d = std::min(std::max(d, kMinDelaySamples), maxDelay);
        combs_[c].delaySamples = d;
    }
}

float ExhaustDsp::process(float in, float valveOpen) noexcept {
    if (bufSize_ <= 0) return 0.0f;

    feedback_ += smoothCoef_ * (targetFeedback_ - feedback_);
    dampCoef_ += smoothCoef_ * (targetDampCoef_ - dampCoef_);
    gain_ += smoothCoef_ * (targetGain_ - gain_);
    dryMix_ += smoothCoef_ * (targetDryMix_ - dryMix_);
    wetMix_ += smoothCoef_ * (targetWetMix_ - wetMix_);

    // Dynamic exhaust-valve modulation (Farnell-style boundary condition):
    // open valve lowers internal reflection and vents pressure out; closed valve traps & reflects.
    const float vOpen = clampf(valveOpen, 0.0f, 1.0f);
    const float fb = clampf(feedback_ * (1.0f - 0.28f * vOpen), 0.0f, kMaxFeedback);
    const float ventGain = 0.86f + 0.30f * vOpen;
    const float dc = clampf(dampCoef_, 0.001f, 1.0f);
    const float g = clampf(gain_, 0.0f, 1.8f);

    // Bounded asymmetric saturation creates meaty even harmonics (DC removed downstream by masterDc_).
    const float input = warmExhaustShape(in * 0.78f, 0.25f);
    static constexpr float kTubeWeights[kNumCombs] = {0.38f, 0.26f, 0.21f, 0.15f};
    float sum = 0.0f;

    for (int c = 0; c < kNumCombs; ++c) {
        Comb& comb = combs_[c];
        int32_t readIdx = comb.writeIdx - comb.delaySamples;
        if (readIdx < 0) readIdx += bufSize_;
        if (readIdx >= bufSize_) readIdx -= bufSize_;

        const float delayed = comb.buffer[static_cast<size_t>(readIdx)];
        comb.lpState += dc * (delayed - comb.lpState);
        if (!(comb.lpState == comb.lpState)) comb.lpState = 0.0f;

        const float crossCoupling = (c > 0) ? (0.06f * sum) : 0.0f;
        const float writeVal = fastTanh(input * 0.54f + fb * comb.lpState + crossCoupling);
        comb.buffer[static_cast<size_t>(comb.writeIdx)] = writeVal;
        comb.writeIdx = (comb.writeIdx + 1 >= bufSize_) ? 0 : (comb.writeIdx + 1);

        sum += delayed * kTubeWeights[c];
    }

    const float rawWet = sum * g * ventGain;
    // Pass comb output through the 2nd-order Biquad Formant Bank (-12 dB/oct per stage).
    float shaped = headerEq_.process(rawWet * 0.75f + in * 0.35f);
    shaped = bodyShelf_.process(shaped);
    shaped = chestPeak_.process(shaped);
    shaped = howlPeak_.process(shaped);
    shaped = pipeLp_.process(shaped);

    return fastTanh(shaped * 0.85f);
}

void ExhaustDsp::reset() noexcept {
    for (int c = 0; c < kNumCombs; ++c) {
        Comb& comb = combs_[c];
        std::fill(comb.buffer.begin(), comb.buffer.end(), 0.0f);
        comb.writeIdx = 0;
        comb.lpState = 0.0f;
    }
    headerEq_.reset();
    bodyShelf_.reset();
    chestPeak_.reset();
    howlPeak_.reset();
    pipeLp_.reset();
    feedback_ = targetFeedback_;
    dampCoef_ = targetDampCoef_;
    gain_ = targetGain_;
    dryMix_ = targetDryMix_;
    wetMix_ = targetWetMix_;
    currentFreqHz_ = -1.0f;
    updated_ = false;
}
