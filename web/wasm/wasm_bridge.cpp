#include <cstdint>
#include <cstdlib>
#include <new>

#include "EngineSynth.h"

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#define WASM_EXPORT EMSCRIPTEN_KEEPALIVE
#else
#define WASM_EXPORT
#endif

extern "C" {

WASM_EXPORT int32_t wasm_telemetry_size() noexcept {
    return EngineSynth::kTelemetrySize;
}

WASM_EXPORT int32_t wasm_max_ignition_angles() noexcept {
    return EngineSynth::kMaxIgnitionAngles;
}

WASM_EXPORT void* wasm_alloc(int32_t bytes) noexcept {
    if (bytes <= 0) return nullptr;
    return std::malloc(static_cast<size_t>(bytes));
}

WASM_EXPORT void wasm_free(void* ptr) noexcept {
    std::free(ptr);
}

WASM_EXPORT EngineSynth* wasm_create(int32_t sampleRate, int32_t channelCount) noexcept {
    auto* synth = new (std::nothrow) EngineSynth();
    if (synth == nullptr) return nullptr;
    synth->prepare(sampleRate > 0 ? sampleRate : 48000,
                   channelCount > 0 ? channelCount : 2);
    return synth;
}

WASM_EXPORT void wasm_destroy(EngineSynth* synth) noexcept {
    delete synth;
}

WASM_EXPORT void wasm_prepare(EngineSynth* synth, int32_t sampleRate,
                              int32_t channelCount) noexcept {
    if (synth == nullptr) return;
    synth->prepare(sampleRate > 0 ? sampleRate : 48000,
                   channelCount > 0 ? channelCount : 2);
}

// 23-parameter parity with NativeAudioBridge.nativeSetConfig
WASM_EXPORT void wasm_set_config(
        EngineSynth* synth,
        int32_t cylinders,
        const float* ignitionAnglesDeg,
        int32_t angleCount,
        int32_t defaultGear,
        int32_t ignitionEnabled,
        float redlineRpm,
        float idleRpm,
        float revResponse,
        float engineBrakeIntensity,
        float revLimitFreqHz,
        float combustionCrispness,
        float exhaustFlow,
        float toneThickness,
        float exhaustFreqHz,
        float exhaustResonance,
        float exhaustOpenness,
        float highRpmHowl,
        float intakeRoar,
        float exhaustBass,
        int32_t backfireEnabled,
        float backfireFrequency,
        float backfireIntensity,
        float backfireTone,
        int32_t backfireMaxPops) noexcept {
    if (synth == nullptr) return;
    synth->setConfig(
            static_cast<int>(cylinders),
            ignitionAnglesDeg,
            static_cast<int>(angleCount),
            static_cast<int>(defaultGear),
            ignitionEnabled != 0,
            redlineRpm,
            idleRpm,
            revResponse,
            engineBrakeIntensity,
            revLimitFreqHz,
            combustionCrispness,
            exhaustFlow,
            toneThickness,
            exhaustFreqHz,
            exhaustResonance,
            exhaustOpenness,
            highRpmHowl,
            intakeRoar,
            exhaustBass,
            backfireEnabled != 0,
            backfireFrequency,
            backfireIntensity,
            backfireTone,
            static_cast<int>(backfireMaxPops));
}

WASM_EXPORT void wasm_set_controls(EngineSynth* synth, float throttle, int32_t gear,
                                   int32_t ignitionEnabled, float masterGain) noexcept {
    if (synth == nullptr) return;
    synth->setControls(throttle, static_cast<int>(gear), ignitionEnabled != 0, masterGain);
}

WASM_EXPORT void wasm_render(EngineSynth* synth, float* interleavedOut,
                             int32_t numFrames) noexcept {
    if (synth == nullptr || interleavedOut == nullptr || numFrames <= 0) return;
    synth->render(interleavedOut, numFrames);
}

WASM_EXPORT void wasm_read_telemetry(const EngineSynth* synth, float* out) noexcept {
    if (synth == nullptr || out == nullptr) return;
    synth->readTelemetry(out);
}

}  // extern "C"
