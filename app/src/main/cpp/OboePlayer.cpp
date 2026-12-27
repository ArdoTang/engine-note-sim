#include "OboePlayer.h"

#include <android/log.h>

namespace {
constexpr const char* kLogTag = "OboePlayer";
}

OboePlayer::~OboePlayer() {
    close();
}

bool OboePlayer::openStreamLocked() {
    oboe::AudioStreamBuilder builder;
    builder.setDirection(oboe::Direction::Output);
    builder.setPerformanceMode(oboe::PerformanceMode::LowLatency);
    builder.setFormat(oboe::AudioFormat::Float);
    builder.setChannelCount(2);
    builder.setUsage(oboe::Usage::Game);
    builder.setContentType(oboe::ContentType::Music);
    builder.setDataCallback(this);
    builder.setErrorCallback(this);

    std::shared_ptr<oboe::AudioStream> stream;
    const oboe::Result openResult = builder.openStream(stream);
    if (openResult != oboe::Result::OK || !stream) {
        __android_log_print(ANDROID_LOG_ERROR, kLogTag,
                            "openStream failed: %d", static_cast<int>(openResult));
        return false;
    }

    // Always query the real device parameters; never assume 44.1/48 kHz.
    int32_t sampleRate = stream->getSampleRate();
    int32_t channelCount = stream->getChannelCount();
    if (sampleRate <= 0) sampleRate = 48000;
    if (channelCount <= 0) channelCount = 2;

    stream_ = stream;

    // Allocate DSP buffers before the stream starts (control thread only).
    if (synth_ != nullptr) {
        synth_->prepare(sampleRate, channelCount);
    }

    // Triple-buffer burst sizing reduces occasional xrun clicks/pops on real Android devices
    // while keeping low latency (typically ~12-16 ms).
    const int32_t framesPerBurst = stream->getFramesPerBurst();
    if (framesPerBurst > 0) {
        const int32_t target = framesPerBurst * 3;
        const oboe::Result sizeResult = stream->setBufferSizeInFrames(target);
        if (sizeResult != oboe::Result::OK) {
            __android_log_print(ANDROID_LOG_WARN, kLogTag,
                                "setBufferSizeInFrames failed: %d",
                                static_cast<int>(sizeResult));
        }
    }
    return true;
}

bool OboePlayer::start(EngineSynth* synth) {
    std::lock_guard<std::mutex> lock(controlMutex_);
    if (synth == nullptr) return false;
    synth_ = synth;

    if (stream_) {
        const oboe::StreamState state = stream_->getState();
        if (state == oboe::StreamState::Closed || state == oboe::StreamState::Disconnected) {
            stream_.reset();
        }
    }

    if (!stream_) {
        if (!openStreamLocked()) {
            running_.store(false, std::memory_order_release);
            return false;
        }
    }

    const oboe::StreamState state = stream_->getState();
    if (state == oboe::StreamState::Started) {
        running_.store(true, std::memory_order_release);
        return true;
    }

    const oboe::Result startResult = stream_->requestStart();
    if (startResult != oboe::Result::OK) {
        __android_log_print(ANDROID_LOG_ERROR, kLogTag,
                            "requestStart failed: %d", static_cast<int>(startResult));
        stream_->close();
        stream_.reset();
        running_.store(false, std::memory_order_release);
        return false;
    }

    running_.store(true, std::memory_order_release);
    return true;
}

void OboePlayer::stop() {
    std::lock_guard<std::mutex> lock(controlMutex_);
    if (stream_) {
        const oboe::StreamState state = stream_->getState();
        if (state == oboe::StreamState::Started || state == oboe::StreamState::Starting ||
            state == oboe::StreamState::Pausing || state == oboe::StreamState::Paused) {
            const oboe::Result stopResult = stream_->requestStop();
            if (stopResult != oboe::Result::OK) {
                __android_log_print(ANDROID_LOG_WARN, kLogTag,
                                    "requestStop failed: %d", static_cast<int>(stopResult));
            }
        }
        const oboe::StreamState after = stream_->getState();
        if (after == oboe::StreamState::Closed || after == oboe::StreamState::Disconnected) {
            stream_.reset();
        }
    }
    running_.store(false, std::memory_order_release);
}

void OboePlayer::close() {
    std::lock_guard<std::mutex> lock(controlMutex_);
    running_.store(false, std::memory_order_release);
    if (stream_) {
        const oboe::StreamState state = stream_->getState();
        if (state == oboe::StreamState::Started || state == oboe::StreamState::Starting ||
            state == oboe::StreamState::Pausing || state == oboe::StreamState::Paused) {
            stream_->requestStop();
        }
        stream_->close();
        stream_.reset();
    }
}

oboe::DataCallbackResult OboePlayer::onAudioReady(oboe::AudioStream* oboeStream, void* audioData,
                                                  int32_t numFrames) {
    if (synth_ == nullptr || audioData == nullptr || numFrames <= 0) {
        return oboe::DataCallbackResult::Stop;
    }
    if (oboeStream == nullptr || oboeStream->getFormat() != oboe::AudioFormat::Float) {
        return oboe::DataCallbackResult::Stop;
    }
    auto* out = static_cast<float*>(audioData);
    synth_->render(out, numFrames);
    return oboe::DataCallbackResult::Continue;
}

void OboePlayer::onErrorAfterClose(oboe::AudioStream* oboeStream, oboe::Result error) {
    (void) oboeStream;
    (void) error;
    // Do not block or log here. A subsequent start() sees the Closed stream
    // state and reopens it.
    running_.store(false, std::memory_order_release);
}
