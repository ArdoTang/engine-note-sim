#include "ExhaustDsp.h"

#include <algorithm>
#include <cmath>

namespace {
    constexpr float kTwoPi = 6.28318530717958647692f;
    constexpr int32_t kMaxDelaySamples = 16384;
    constexpr int32_t kMinDelaySamples = 8;
    // Lower ceiling prevents harsh metallic ringing on multi-cylinder high RPM.
    constexpr float kMaxFeedback = 0.76f;

    inline float clampf(float v, float lo, float hi) noexcept {
        return v < lo ? lo : (v > hi ? hi : v);
    }

    inline int clampi(int v, int lo, int hi) noexcept {
        return v < lo ? lo : (v > hi ? hi : v);
    }

    inline float onePoleCoef(float hz, float sr) noexcept {
        if (hz <= 0.0f || sr <= 0.0f) return 0.0f;
        return clampf(1.0f - std::exp(-kTwoPi * hz / sr), 0.0f, 1.0f);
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

void Biquad::setHighShelf(float hz, float gainDb, float slope, float sr) noexcept {
    const float safeSr = sr > 1.0f ? sr : 48000.0f;
    const float fc = clampf(hz, 120.0f, safeSr * 0.45f);
    const float A = std::pow(10.0f, clampf(gainDb, -18.0f, 18.0f) / 40.0f);
    const float w0 = kTwoPi * fc / safeSr;
    const float cosW0 = std::cos(w0);
    const float sinW0 = std::sin(w0);
    const float S = clampf(slope, 0.25f, 1.5f);
    const float alpha = sinW0 * 0.5f * std::sqrt(std::max(0.0f, (A + 1.0f / A) * (1.0f / S - 1.0f) + 2.0f));
    const float twoSqrtAAlpha = 2.0f * std::sqrt(A) * alpha;
    const float a0 = (A + 1.0f) - (A - 1.0f) * cosW0 + twoSqrtAAlpha;
    const float invA0 = 1.0f / std::max(a0, 1e-6f);
    b0 = A * ((A + 1.0f) + (A - 1.0f) * cosW0 + twoSqrtAAlpha) * invA0;
    b1 = -2.0f * A * ((A - 1.0f) + (A + 1.0f) * cosW0) * invA0;
    b2 = A * ((A + 1.0f) + (A - 1.0f) * cosW0 - twoSqrtAAlpha) * invA0;
    a1 = 2.0f * ((A - 1.0f) - (A + 1.0f) * cosW0) * invA0;
    a2 = ((A + 1.0f) - (A - 1.0f) * cosW0 - twoSqrtAAlpha) * invA0;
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
    tiltShelf_.reset();
    pipeLp_.reset();

    smoothCoef_ = clampf(1.0f - std::exp(-1.0f / (0.018f * static_cast<float>(sampleRate_))), 0.0f, 1.0f);

    currentEffectiveFreq_ = -1.0f;
    updated_ = false;

    setParams(118.0f, 0.58f, 0.72f, 4, 0.72f, 0.60f, 0.0f, 0.60f, 0.0f);
}

void ExhaustDsp::setParams(float freqHz, float resonance, float openness, int cylinders,
                           float howl, float bass, float rpmNorm,
                           float thickness, float throttle) noexcept {
    const float f = clampf(freqHz, 55.0f, 200.0f);
    const float r = clampf(resonance, 0.0f, 1.0f);
    const float o = clampf(openness, 0.0f, 1.0f);
    const float h = clampf(howl, 0.0f, 1.0f);
    const float b = clampf(bass, 0.0f, 1.0f);
    const float rn = clampf(rpmNorm, 0.0f, 1.0f);
    const float th = clampf(thickness, 0.0f, 1.0f);
    const float tr = clampf(throttle, 0.0f, 1.0f);
    const int cyl = clampi(cylinders, 1, 6);
    const float sr = static_cast<float>(sampleRate_);

    // Dynamic exhaust-gas temperature compensation (c ~ 331.3 * sqrt(1 + T/273.15)):
    // ~300C idle/coast (~480 m/s) -> ~580C WOT high RPM (~575 m/s), ~+18% resonance shift.
    const float tempShift = 1.0f + 0.18f * clampf(0.55f * rn + 0.45f * tr, 0.0f, 1.0f);
    const float effFreq = clampf(f * tempShift, 55.0f, 260.0f);

    // Keep feedback restrained on higher cylinder counts so pulses never smear into hiss.
    float cylFbScale = 0.72f;
    float cylWetScale = 0.78f;
    float cylDryBoost = 0.0f;
    float cylHowlScale = 1.0f;
    if (cyl == 1) {
        cylFbScale = 0.28f;
        cylWetScale = 0.44f;
        cylDryBoost = 0.34f;
        cylHowlScale = 0.52f;
    } else if (cyl == 2) {
        cylFbScale = 0.50f;
        cylWetScale = 0.62f;
        cylDryBoost = 0.20f;
        cylHowlScale = 0.74f;
    } else if (cyl == 3) {
        cylFbScale = 0.64f;
        cylWetScale = 0.74f;
        cylDryBoost = 0.10f;
        cylHowlScale = 0.90f;
    }

    const float baseFb = 0.05f + r * 0.78f;
    targetFreq_ = effFreq;
    targetFeedback_ = clampf(baseFb * cylFbScale, 0.0f, kMaxFeedback);

    // Waveguide loop damping controlled cleanly by openness (muffled wool <-> open tube).
    const float loopLpHz = 420.0f * std::pow(5400.0f / 420.0f, clampf(o * 0.85f + rn * 0.15f, 0.0f, 1.0f));
    targetDampCoef_ = std::max(onePoleCoef(loopLpHz, sr), 0.015f);

    targetGain_ = 0.68f + o * 0.74f;
    targetWetMix_ = clampf((0.24f + r * 0.64f) * cylWetScale, 0.12f, 0.84f);
    targetDryMix_ = clampf((0.78f - r * 0.28f) + cylDryBoost * 0.28f, 0.28f, 0.90f);

    // 1. Header primary pipe resonance peaking EQ (stronger & clearly tied to effFreq).
    headerEq_.setPeaking(effFreq * 2.0f, 2.0f, 3.0f + r * 6.5f, sr);

    // 2. Phone-audible bass body Low-Shelf shifted slightly higher (135..240 Hz).
    const float shelfDb = -3.0f + b * 12.5f - rn * 1.5f;
    bodyShelf_.setLowShelf(clampf(effFreq * 1.35f, 130.0f, 240.0f), shelfDb, 0.82f, sr);

    // 3. Mid-pipe chest roar peaking EQ (380..540 Hz).
    const float chestFreq = 380.0f + 160.0f * rn;
    chestPeak_.setPeaking(chestFreq, 1.25f, 2.0f + b * 4.5f, sr);

    // 4. Dynamic metallic high-RPM howl peaking EQ (moderate Q/gain to avoid amplifying hiss).
    const float howlFreq = 1050.0f + 1450.0f * rn;
    const float howlDb = (h * cylHowlScale) * (1.5f + 7.5f * rn * rn + 1.5f * rn);
    howlPeak_.setPeaking(howlFreq, 1.9f, howlDb, sr);

    // 5. High-shelf brightness tilt for toneThickness (distinct from pipeLp_ openness!).
    const float tiltDb = -7.5f + th * 13.0f;
    tiltShelf_.setHighShelf(1400.0f, tiltDb, 0.75f, sr);

    // 6. 2nd-order openness Low-Pass (baffled stock 520 Hz <-> straight pipe 6800 Hz).
    const float pipeLpHz = 520.0f * std::pow(6800.0f / 520.0f, clampf(o * 0.88f + rn * 0.12f, 0.0f, 1.0f));
    pipeLp_.setLowPass(pipeLpHz, 0.72f, sr);

    if (!updated_) {
        feedback_ = targetFeedback_;
        dampCoef_ = targetDampCoef_;
        gain_ = targetGain_;
        dryMix_ = targetDryMix_;
        wetMix_ = targetWetMix_;
        updated_ = true;
    }

    if (currentEffectiveFreq_ < 0.0f || std::fabs(effFreq - currentEffectiveFreq_) > 0.35f) {
        currentEffectiveFreq_ = effFreq;
        applyDelayLengths(effFreq);
    }
}

void ExhaustDsp::applyDelayLengths(float effFreqHz) noexcept {
    if (bufSize_ <= 0) return;
    const float sr = static_cast<float>(sampleRate_);
    const float baseDelay = sr / std::max(effFreqHz, 20.0f);
    const int32_t maxDelay = bufSize_ - 2;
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

    const float vOpen = clampf(valveOpen, 0.0f, 1.0f);
    const float fb = clampf(feedback_ * (1.0f - 0.30f * vOpen), 0.0f, kMaxFeedback);
    const float ventGain = 0.84f + 0.32f * vOpen;
    const float dc = clampf(dampCoef_, 0.001f, 1.0f);
    const float g = clampf(gain_, 0.0f, 1.8f);

    const float input = warmExhaustShape(in * 0.78f, 0.20f);
    static constexpr float kTubeWeights[kNumCombs] = {0.42f, 0.25f, 0.19f, 0.14f};
    float sum = 0.0f;

    for (int c = 0; c < kNumCombs; ++c) {
        Comb& comb = combs_[c];
        int32_t readIdx = comb.writeIdx - comb.delaySamples;
        if (readIdx < 0) readIdx += bufSize_;
        if (readIdx >= bufSize_) readIdx -= bufSize_;

        const float delayed = comb.buffer[static_cast<size_t>(readIdx)];
        comb.lpState += dc * (delayed - comb.lpState);
        if (!(comb.lpState == comb.lpState)) comb.lpState = 0.0f;

        const float crossCoupling = (c > 0) ? (0.03f * sum) : 0.0f;
        const float writeVal = fastTanh(input * 0.56f + fb * comb.lpState + crossCoupling);
        comb.buffer[static_cast<size_t>(comb.writeIdx)] = writeVal;
        comb.writeIdx = (comb.writeIdx + 1 >= bufSize_) ? 0 : (comb.writeIdx + 1);

        sum += delayed * kTubeWeights[c];
    }

    const float rawWet = sum * g * ventGain;
    float shaped = headerEq_.process(rawWet * 0.76f + in * 0.34f);
    shaped = bodyShelf_.process(shaped);
    shaped = chestPeak_.process(shaped);
    shaped = howlPeak_.process(shaped);
    shaped = tiltShelf_.process(shaped);
    shaped = pipeLp_.process(shaped);

    return fastTanh(shaped * 0.86f);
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
    tiltShelf_.reset();
    pipeLp_.reset();
    feedback_ = targetFeedback_;
    dampCoef_ = targetDampCoef_;
    gain_ = targetGain_;
    dryMix_ = targetDryMix_;
    wetMix_ = targetWetMix_;
    currentEffectiveFreq_ = -1.0f;
    updated_ = false;
}
