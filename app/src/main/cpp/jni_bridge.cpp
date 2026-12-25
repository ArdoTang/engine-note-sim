#include <jni.h>

#include <cstdint>
#include <new>

#include "EngineSynth.h"
#include "OboePlayer.h"

namespace {
struct NativeEngine {
    EngineSynth synth;
    OboePlayer player;
};

inline NativeEngine* engineFromHandle(jlong handle) noexcept {
    return reinterpret_cast<NativeEngine*>(static_cast<intptr_t>(handle));
}
}  // namespace

extern "C" {

JNIEXPORT jlong JNICALL
Java_com_example_engine_1note_1sim_audio_NativeAudioBridge_nativeCreate(JNIEnv*, jobject) {
    NativeEngine* engine = new (std::nothrow) NativeEngine();
    return reinterpret_cast<jlong>(engine);
}

JNIEXPORT void JNICALL
Java_com_example_engine_1note_1sim_audio_NativeAudioBridge_nativeDestroy(JNIEnv*, jobject,
                                                                         jlong handle) {
    NativeEngine* engine = engineFromHandle(handle);
    if (engine == nullptr) return;
    engine->player.close();
    delete engine;
}

JNIEXPORT jboolean JNICALL
Java_com_example_engine_1note_1sim_audio_NativeAudioBridge_nativeStart(JNIEnv*, jobject,
                                                                       jlong handle) {
    NativeEngine* engine = engineFromHandle(handle);
    if (engine == nullptr) return JNI_FALSE;
    return engine->player.start(&engine->synth) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL
Java_com_example_engine_1note_1sim_audio_NativeAudioBridge_nativeStop(JNIEnv*, jobject,
                                                                      jlong handle) {
    NativeEngine* engine = engineFromHandle(handle);
    if (engine == nullptr) return;
    engine->player.stop();
}

JNIEXPORT void JNICALL
Java_com_example_engine_1note_1sim_audio_NativeAudioBridge_nativeSetConfig(
        JNIEnv* env, jobject, jlong handle, jint cylinders, jfloatArray ignitionAngles,
        jint defaultGear, jboolean ignitionEnabled, jfloat redlineRpm, jfloat idleRpm,
        jfloat revResponse, jfloat engineBrakeIntensity, jfloat revLimitFreqHz,
        jfloat combustionCrispness, jfloat exhaustFlow, jfloat toneThickness,
        jfloat exhaustFreqHz, jfloat exhaustResonance, jfloat exhaustOpenness,
        jfloat highRpmHowl, jfloat intakeRoar, jfloat exhaustBass,
        jboolean backfireEnabled, jfloat backfireFrequency, jfloat backfireIntensity,
        jfloat backfireTone, jint backfireMaxPops) {
    NativeEngine* engine = engineFromHandle(handle);
    if (engine == nullptr) return;

    float angles[EngineSynth::kMaxIgnitionAngles] = {};
    int angleCount = 0;
    if (ignitionAngles != nullptr && env != nullptr) {
        const jsize len = env->GetArrayLength(ignitionAngles);
        angleCount = static_cast<int>(len);
        if (angleCount > EngineSynth::kMaxIgnitionAngles) {
            angleCount = EngineSynth::kMaxIgnitionAngles;
        }
        if (angleCount < 0) angleCount = 0;
        if (angleCount > 0) {
            env->GetFloatArrayRegion(ignitionAngles, 0, angleCount, angles);
        }
    }

    engine->synth.setConfig(
            static_cast<int>(cylinders), angles, angleCount,
            static_cast<int>(defaultGear), ignitionEnabled != JNI_FALSE,
            static_cast<float>(redlineRpm), static_cast<float>(idleRpm),
            static_cast<float>(revResponse), static_cast<float>(engineBrakeIntensity),
            static_cast<float>(revLimitFreqHz), static_cast<float>(combustionCrispness),
            static_cast<float>(exhaustFlow), static_cast<float>(toneThickness),
            static_cast<float>(exhaustFreqHz), static_cast<float>(exhaustResonance),
            static_cast<float>(exhaustOpenness),
            static_cast<float>(highRpmHowl), static_cast<float>(intakeRoar),
            static_cast<float>(exhaustBass),
            backfireEnabled != JNI_FALSE,
            static_cast<float>(backfireFrequency), static_cast<float>(backfireIntensity),
            static_cast<float>(backfireTone), static_cast<int>(backfireMaxPops));
}

JNIEXPORT void JNICALL
Java_com_example_engine_1note_1sim_audio_NativeAudioBridge_nativeSetControls(
        JNIEnv*, jobject, jlong handle, jfloat throttle, jint gear, jboolean ignitionEnabled,
        jfloat masterGain) {
    NativeEngine* engine = engineFromHandle(handle);
    if (engine == nullptr) return;
    engine->synth.setControls(static_cast<float>(throttle), static_cast<int>(gear),
                              ignitionEnabled != JNI_FALSE, static_cast<float>(masterGain));
}

JNIEXPORT void JNICALL
Java_com_example_engine_1note_1sim_audio_NativeAudioBridge_nativeReadTelemetry(
        JNIEnv* env, jobject, jlong handle, jfloatArray out) {
    NativeEngine* engine = engineFromHandle(handle);
    if (engine == nullptr || env == nullptr || out == nullptr) return;
    if (env->GetArrayLength(out) < EngineSynth::kTelemetrySize) return;

    float tmp[EngineSynth::kTelemetrySize] = {};
    engine->synth.readTelemetry(tmp);
    env->SetFloatArrayRegion(out, 0, EngineSynth::kTelemetrySize, tmp);
}

JNIEXPORT jboolean JNICALL
Java_com_example_engine_1note_1sim_audio_NativeAudioBridge_nativeIsRunning(JNIEnv*, jobject,
                                                                           jlong handle) {
    NativeEngine* engine = engineFromHandle(handle);
    if (engine == nullptr) return JNI_FALSE;
    return engine->player.isRunning() ? JNI_TRUE : JNI_FALSE;
}

}  // extern "C"
