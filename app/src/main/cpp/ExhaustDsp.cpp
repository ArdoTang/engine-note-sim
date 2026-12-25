#include "ExhaustDsp.h"

#include <algorithm>
#include <cmath>

namespace {
// Preset table indexed by exhaust id: 0 STOCK, 1 SPORT, 2 STRAIGHT_PIPE, 3 TURBO.
struct Preset {
    float freqHz;
    float feedback;
    float lpHz;
    float gain;
    float pop;
};

constexpr Preset kPresets[4] = {
        {95.0f, 0.70f, 1800.0f, 0.90f, 0.25f},   // STOCK
        {120.0f, 0.80f, 3200.0f, 1.00f, 0.50f},  // SPORT
        {82.0f, 0.88f, 5200.0f, 1.12f, 0.85f},   // STRAIGHT_PIPE
        {70.0f, 0.84f, 2600.0f, 1.00f, 0.40f},   // TURBO
};

// Second comb is detuned slightly to create a broader exhaust resonance.
constexpr float kCombDetune = 1.31f;
constexpr int32_t kMaxDelaySamples = 16384;
constexpr int32_t kMinDelaySamples = 8;

inline float onePoleCoef(float hz, float sr) noexcept {
    if (hz <= 0.0f || sr <= 0.0f) return 0.0f;
    float a = 1.0f - std::exp(-6.2831853f * hz / sr);
    return std::min(std::max(a, 0.0f), 1.0f);
}
}  // namespace

void ExhaustDsp::prepare(int32_t sampleRate) noexcept {
    sampleRate_ = sampleRate > 0 ? sampleRate : 48000;

    // Lowest preset resonance is ~70 Hz (period ~0.0143 s); keep generous room
    // for low-frequency output even at high native sample rates.
    const float seconds = std::max(0.05f, 4.0f / 50.0f);
    int32_t size = static_cast<int32_t>(seconds * static_cast<float>(sampleRate_)) + 4;
    size = std::min(std::max(size, 256), kMaxDelaySamples);
    bufSize_ = size;

    for (int c = 0; c < kNumCombs; ++c) {
        combs_[c].buffer.assign(static_cast<size_t>(bufSize_), 0.0f);
        combs_[c].writeIdx = 0;
        combs_[c].lpState = 0.0f;
        combs_[c].delaySamples = kMinDelaySamples;
    }

    // Smoothing (~25 ms time constant) for preset parameter changes.
    smoothCoef_ = 1.0f - std::exp(-1.0f / (0.025f * static_cast<float>(sampleRate_)));
    smoothCoef_ = std::min(std::max(smoothCoef_, 0.0f), 1.0f);
    updated_ = false;

    setPreset(0);
}

void ExhaustDsp::setPreset(int exhaustType) noexcept {
    const int idx = (exhaustType >= 0 && exhaustType < 4) ? exhaustType : 0;
    const Preset& p = kPresets[idx];
    targetFreq_ = p.freqHz;
    targetFeedback_ = std::min(std::max(p.feedback, 0.0f), 0.92f);
    targetDampCoef_ = std::max(onePoleCoef(p.lpHz, static_cast<float>(sampleRate_)), 0.02f);
    targetGain_ = p.gain;
    popFactor_ = p.pop;

    if (!updated_) {
        feedback_ = targetFeedback_;
        dampCoef_ = targetDampCoef_;
        gain_ = targetGain_;
        updated_ = true;
    }
    applyDelayLengths();
}

void ExhaustDsp::applyDelayLengths() noexcept {
    if (bufSize_ <= 0) return;
    const float sr = static_cast<float>(sampleRate_);
    const float baseDelay = sr / std::max(targetFreq_, 20.0f);
    const int32_t maxDelay = bufSize_ - 2;
    for (int c = 0; c < kNumCombs; ++c) {
        const float mul = (c == 0) ? 1.0f : kCombDetune;
        int32_t d = static_cast<int32_t>(baseDelay * mul);
        d = std::min(std::max(d, kMinDelaySamples), maxDelay);
        combs_[c].delaySamples = d;
    }
}

float ExhaustDsp::process(float in) noexcept {
    if (bufSize_ <= 0) return 0.0f;

    feedback_ += smoothCoef_ * (targetFeedback_ - feedback_);
    dampCoef_ += smoothCoef_ * (targetDampCoef_ - dampCoef_);
    gain_ += smoothCoef_ * (targetGain_ - gain_);

    // Hard safety bounds.
    const float fb = std::min(std::max(feedback_, 0.0f), 0.92f);
    const float dc = std::min(std::max(dampCoef_, 0.001f), 1.0f);
    const float g = std::min(std::max(gain_, 0.0f), 2.0f);

    const float input = std::min(std::max(in, -4.0f), 4.0f);
    float sum = 0.0f;

    for (int c = 0; c < kNumCombs; ++c) {
        Comb& comb = combs_[c];
        int32_t readIdx = comb.writeIdx - comb.delaySamples;
        if (readIdx < 0) readIdx += bufSize_;
        if (readIdx >= bufSize_) readIdx -= bufSize_;

        const float delayed = comb.buffer[static_cast<size_t>(readIdx)];
        comb.lpState += dc * (delayed - comb.lpState);  // loop damping
        if (!(comb.lpState == comb.lpState)) comb.lpState = 0.0f;  // NaN guard

        const float writeVal = fastTanh(input * 0.5f + fb * comb.lpState);
        comb.buffer[static_cast<size_t>(comb.writeIdx)] = writeVal;
        comb.writeIdx = (comb.writeIdx + 1 >= bufSize_) ? 0 : (comb.writeIdx + 1);

        sum += delayed;
    }

    const float mixed = (sum * 0.5f) * g;
    return fastTanh(mixed);
}

void ExhaustDsp::reset() noexcept {
    for (int c = 0; c < kNumCombs; ++c) {
        Comb& comb = combs_[c];
        std::fill(comb.buffer.begin(), comb.buffer.end(), 0.0f);
        comb.writeIdx = 0;
        comb.lpState = 0.0f;
    }
    feedback_ = targetFeedback_;
    dampCoef_ = targetDampCoef_;
    gain_ = targetGain_;
    updated_ = false;
}
