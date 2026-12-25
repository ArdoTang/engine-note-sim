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
        combs_[c].delaySamples = static_cast<float>(kMinDelaySamples);
    }

    headerEq_.reset();
    bodyShelf_.reset();
    chestPeak_.reset();
    howlPeak_.reset();
    tiltShelf_.reset();
    pipeLp_.reset();

    smoothCoef_ = clampf(1.0f - std::exp(-1.0f / (0.018f * static_cast<float>(sampleRate_))), 0.0f, 1.0f);

    currentEffectiveFreq_ = -1.0f;
    trackedFreq_ = -1.0f;
    overrun_ = 0.0f;
    lastTubeSum_ = 0.0f;
    updated_ = false;

    setParams(118.0f, 0.58f, 0.72f, 4, 0.72f, 0.60f, 0.0f, 0.60f, 0.0f, 0.0f);
}

void ExhaustDsp::setParams(float freqHz, float resonance, float openness, int cylinders,
                           float howl, float bass, float rpmNorm,
                           float thickness, float throttle, float overrun,
                           float rpm) noexcept {
    const float f = clampf(freqHz, 55.0f, 200.0f);
    const float r = clampf(resonance, 0.0f, 1.0f);
    const float o = clampf(openness, 0.0f, 1.0f);
    const float h = clampf(howl, 0.0f, 1.0f);
    const float b = clampf(bass, 0.0f, 1.0f);
    const float rn = clampf(rpmNorm, 0.0f, 1.0f);
    const float th = clampf(thickness, 0.0f, 1.0f);
    const float tr = clampf(throttle, 0.0f, 1.0f);
    const float ov = clampf(overrun, 0.0f, 1.0f);
    const int cyl = clampi(cylinders, 1, 6);
    const float sr = static_cast<float>(sampleRate_);
    overrun_ = ov;

    // Dynamic exhaust-gas temperature compensation (c ~ 331.3 * sqrt(1 + T/273.15)):
    // ~300C idle/coast (~480 m/s) -> ~580C WOT high RPM (~575 m/s), ~+18% resonance shift.
    // On overrun, converge the shift toward the base pipe frequency instead of chasing falling RPM.
    const float tempShift = 1.0f + 0.18f * clampf(0.55f * rn + 0.45f * tr, 0.0f, 1.0f) *
                                           (1.0f - 0.78f * ov);
    const float effFreq = clampf(f * tempShift, 55.0f, 260.0f);

    // Keep feedback & howl restrained on higher cylinder counts to prevent harsh piercing hiss.
    float cylFbScale = 0.70f;
    float cylWetScale = 0.76f;
    float cylDryBoost = 0.0f;
    float cylHowlScale = 0.78f;
    if (cyl == 1) {
        cylFbScale = 0.28f;
        cylWetScale = 0.44f;
        cylDryBoost = 0.40f;
        cylHowlScale = 0.52f;
    } else if (cyl == 2) {
        cylFbScale = 0.48f;
        cylWetScale = 0.60f;
        cylDryBoost = 0.28f;
        cylHowlScale = 0.70f;
    } else if (cyl == 3) {
        cylFbScale = 0.60f;
        cylWetScale = 0.72f;
        cylDryBoost = 0.20f;
        cylHowlScale = 0.80f;
    } else if (cyl == 5) {
        cylFbScale = 0.58f;
        cylWetScale = 0.74f;
        cylDryBoost = 0.16f;
        cylHowlScale = 0.60f;
    } else if (cyl >= 6) {
        cylFbScale = 0.54f;
        cylWetScale = 0.72f;
        cylDryBoost = 0.16f;
        cylHowlScale = 0.50f;
    } else {
        cylDryBoost = 0.18f;
    }

    const float baseFb = 0.05f + r * 0.78f;
    targetFreq_ = effFreq;
    targetFeedback_ = clampf(baseFb * cylFbScale * (1.0f - 0.22f * ov), 0.0f, kMaxFeedback);

    // Waveguide loop damping: openness opens the tube; overrun automatically converges brightness.
    const float loopSrc = clampf(o * 0.96f + rn * 0.04f, 0.0f, 1.0f);
    const float loopLpHz = 420.0f * std::pow(5400.0f / 420.0f, loopSrc * (1.0f - 0.58f * ov));
    targetDampCoef_ = std::max(onePoleCoef(loopLpHz, sr), 0.015f);

    targetGain_ = (0.68f + o * 0.74f) * (1.0f - 0.14f * ov);
    targetWetMix_ = clampf((0.24f + r * 0.64f) * cylWetScale * (1.0f - 0.18f * ov), 0.10f, 0.84f);
    targetDryMix_ = clampf((0.78f - r * 0.28f) + cylDryBoost * 0.28f + 0.10f * ov, 0.28f, 0.94f);

    // 1. Header primary pipe resonance peaking EQ (stronger & clearly tied to effFreq).
    headerEq_.setPeaking(effFreq * 2.0f, 2.0f, (3.0f + r * 6.5f) * (1.0f - 0.35f * ov), sr);

    // 2. Low-mid body Low-Shelf: stays anchored at high RPM instead of thinning out.
    const float shelfDb = -1.5f + b * 12.5f + rn * 4.5f - 1.0f * ov;
    bodyShelf_.setLowShelf(clampf(effFreq * 1.90f, 180.0f, 340.0f), shelfDb + 1.5f, 0.78f, sr);

    // 3. Dynamic firing-fundamental chest roar peaking EQ (220..680 Hz body support).
    const float firingHz = (rpm > 100.0f) ? (rpm * static_cast<float>(cyl) / 120.0f)
                                          : (effFreq * 1.5f);
    const float chestFreq = clampf(firingHz * 0.95f, 220.0f, 680.0f);
    const float chestDb = (3.5f + b * 5.2f + 3.2f * rn) * (1.0f - 0.20f * ov);
    chestPeak_.setPeaking(chestFreq, 1.05f, chestDb, sr);

    // 4. Warm straight-through roar peaking EQ (absorptive packing tames harsh >1.5kHz fizz).
    const float howlFreq = 850.0f + 550.0f * rn;
    const float howlDb = (h * cylHowlScale) * (0.3f + 1.0f * rn) *
                         (1.0f - 0.65f * ov);
    howlPeak_.setPeaking(howlFreq, 1.05f, howlDb, sr);

    // 5. High-shelf brightness tilt for toneThickness (tamed top boost, smooth overrun dark tilt).
    const float tiltDb = (-10.5f + th * 9.5f - 3.5f * rn) * (1.0f - 0.45f * ov) - 2.5f * ov;
    tiltShelf_.setHighShelf(1400.0f, tiltDb, 0.75f, sr);

    // 6. 2nd-order openness Low-Pass: cap 5-6 cyl high-RPM brightness; stabilize floor on overrun.
    const float maxPipeHz = (cyl >= 6) ? 2600.0f : (cyl == 5 ? 2800.0f : 3200.0f);
    const float pipeSrc = clampf(o * 0.95f + rn * 0.05f, 0.0f, 1.0f);
    const float activePipeLpHz = 520.0f * std::pow(maxPipeHz / 520.0f, pipeSrc);
    const float overrunPipeLpHz = 1650.0f + 850.0f * o;
    const float pipeLpHz = activePipeLpHz * (1.0f - ov) + overrunPipeLpHz * ov;
    pipeLp_.setLowPass(pipeLpHz, 0.70f, sr);

    if (!updated_) {
        feedback_ = targetFeedback_;
        dampCoef_ = targetDampCoef_;
        gain_ = targetGain_;
        dryMix_ = targetDryMix_;
        wetMix_ = targetWetMix_;
        updated_ = true;
    }

    if (trackedFreq_ < 0.0f || currentEffectiveFreq_ < 0.0f) {
        trackedFreq_ = effFreq;
        currentEffectiveFreq_ = effFreq;
        applyDelayLengths(effFreq);
    } else {
        float tracked = effFreq;
        if (ov > 0.01f) {
            // Slew-limit resonance tracking during overrun so delay lengths do not chase falling RPM.
            const float maxStep = 0.012f + 0.10f * (1.0f - ov);
            tracked = trackedFreq_ + clampf(effFreq - trackedFreq_, -maxStep, maxStep);
        }
        trackedFreq_ = tracked;
        if (std::fabs(trackedFreq_ - currentEffectiveFreq_) > 0.35f) {
            currentEffectiveFreq_ = trackedFreq_;
            applyDelayLengths(currentEffectiveFreq_);
        }
    }
}

void ExhaustDsp::applyDelayLengths(float effFreqHz) noexcept {
    if (bufSize_ <= 0) return;
    const float sr = static_cast<float>(sampleRate_);
    const float baseDelay = sr / std::max(effFreqHz, 20.0f);
    const int32_t maxDelay = bufSize_ - 2;
    static constexpr float kTubeRatios[kNumCombs] = {1.0f, 1.37f, 1.79f, 2.23f};
    for (int c = 0; c < kNumCombs; ++c) {
        float d = baseDelay * kTubeRatios[c];
        d = clampf(d, static_cast<float>(kMinDelaySamples), static_cast<float>(maxDelay));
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
    const float ventGain = (0.84f + 0.32f * vOpen) * (1.0f - 0.10f * overrun_);
    const float dc = clampf(dampCoef_, 0.001f, 1.0f);
    const float g = clampf(gain_, 0.0f, 1.8f);

    // Richer warm even-harmonic saturation adds high-RPM body & missing-fundamental weight.
    const float inputDrive = (0.86f + 0.14f * clampf(targetFreq_ / 220.0f, 0.0f, 1.0f)) *
                             (1.0f - 0.18f * overrun_);
    const float inputBias = 0.28f * (1.0f - 0.20f * overrun_);
    const float input = warmExhaustShape(in * inputDrive, inputBias);
    static constexpr float kTubeWeights[kNumCombs] = {0.42f, 0.25f, 0.19f, 0.14f};
    const float crossCoupling = 0.025f * lastTubeSum_;
    float sum = 0.0f;

    for (int c = 0; c < kNumCombs; ++c) {
        Comb& comb = combs_[c];
        float readPos = static_cast<float>(comb.writeIdx) - comb.delaySamples;
        while (readPos < 0.0f) readPos += static_cast<float>(bufSize_);
        while (readPos >= static_cast<float>(bufSize_)) readPos -= static_cast<float>(bufSize_);
        const int32_t idx0 = static_cast<int32_t>(readPos);
        const int32_t idx1 = (idx0 + 1 >= bufSize_) ? 0 : (idx0 + 1);
        const float frac = readPos - static_cast<float>(idx0);

        const float d0 = comb.buffer[static_cast<size_t>(idx0)];
        const float d1 = comb.buffer[static_cast<size_t>(idx1)];
        const float delayed = d0 + (d1 - d0) * frac;
        comb.lpState += dc * (delayed - comb.lpState);
        if (!(comb.lpState == comb.lpState)) comb.lpState = 0.0f;

        const float writeVal = fastTanh(input * 0.56f + fb * comb.lpState + crossCoupling);
        comb.buffer[static_cast<size_t>(comb.writeIdx)] = writeVal;
        comb.writeIdx = (comb.writeIdx + 1 >= bufSize_) ? 0 : (comb.writeIdx + 1);

        sum += delayed * kTubeWeights[c];
    }
    if (!(sum == sum)) sum = 0.0f;
    lastTubeSum_ = sum;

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
    trackedFreq_ = -1.0f;
    overrun_ = 0.0f;
    lastTubeSum_ = 0.0f;
    updated_ = false;
}


