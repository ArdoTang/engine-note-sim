package com.example.engine_note_sim.audio

object NativeAudioBridge {
    const val TELEMETRY_RPM = 0
    const val TELEMETRY_LOAD = 1
    const val TELEMETRY_GEAR = 2
    const val TELEMETRY_REV_LIMIT = 3
    const val TELEMETRY_BACKFIRE = 4
    const val TELEMETRY_WAVEFORM_OFFSET = 8
    const val TELEMETRY_WAVEFORM_SIZE = 512
    const val TELEMETRY_SIZE = TELEMETRY_WAVEFORM_OFFSET + TELEMETRY_WAVEFORM_SIZE

    init {
        System.loadLibrary("engine_synth")
    }

    external fun nativeCreate(): Long
    external fun nativeDestroy(handle: Long)
    external fun nativeStart(handle: Long): Boolean
    external fun nativeStop(handle: Long)
    external fun nativeSetConfig(
        handle: Long,
        cylinders: Int,
        ignitionAngles: FloatArray,
        defaultGear: Int,
        ignitionEnabled: Boolean,
        redlineRpm: Float,
        idleRpm: Float,
        revResponse: Float,
        engineBrakeIntensity: Float,
        revLimitFreqHz: Float,
        combustionCrispness: Float,
        exhaustFlow: Float,
        toneThickness: Float,
        exhaustFreqHz: Float,
        exhaustResonance: Float,
        exhaustOpenness: Float,
        highRpmHowl: Float,
        intakeRoar: Float,
        exhaustBass: Float,
        backfireEnabled: Boolean,
        backfireFrequency: Float,
        backfireIntensity: Float,
        backfireTone: Float,
        backfireMaxPops: Int,
    )
    external fun nativeSetControls(
        handle: Long,
        throttle: Float,
        gear: Int,
        ignitionEnabled: Boolean,
        masterGain: Float,
    )
    external fun nativeReadTelemetry(handle: Long, out: FloatArray)
    external fun nativeIsRunning(handle: Long): Boolean
}
