#pragma once

#include <atomic>
#include <memory>
#include <mutex>

#include <oboe/Oboe.h>

#include "EngineSynth.h"

// Owns the Oboe output stream and forwards the real-time data callback into
// EngineSynth::render(). All stream lifecycle operations happen on the control
// thread under controlMutex_; the audio callback performs no locking,
// allocation, or logging.
class OboePlayer : public oboe::AudioStreamDataCallback,
                   public oboe::AudioStreamErrorCallback {
public:
    OboePlayer() = default;
    ~OboePlayer() override;

    OboePlayer(const OboePlayer&) = delete;
    OboePlayer& operator=(const OboePlayer&) = delete;

    // Control thread. Opens (if needed), prepares the synth, and starts playback.
    // Safe to call when already running.
    bool start(EngineSynth* synth);

    // Control thread. Stops playback but keeps the stream open for fast resume.
    void stop();

    // Control thread. Stops, closes and releases the stream.
    void close();

    bool isRunning() const noexcept { return running_.load(std::memory_order_acquire); }

    // oboe::AudioStreamDataCallback (audio thread).
    oboe::DataCallbackResult onAudioReady(oboe::AudioStream* oboeStream, void* audioData,
                                          int32_t numFrames) override;

    // oboe::AudioStreamErrorCallback (Oboe error thread; must not block).
    void onErrorAfterClose(oboe::AudioStream* oboeStream, oboe::Result error) override;

private:
    bool openStreamLocked();

    std::mutex controlMutex_;
    std::shared_ptr<oboe::AudioStream> stream_;
    EngineSynth* synth_ = nullptr;
    std::atomic<bool> running_{false};
};
