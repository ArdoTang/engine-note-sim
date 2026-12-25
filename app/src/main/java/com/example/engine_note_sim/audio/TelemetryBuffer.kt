package com.example.engine_note_sim.audio

import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue

class TelemetryBuffer {
    private val raw = FloatArray(NativeAudioBridge.TELEMETRY_SIZE)
    val waveform = FloatArray(NativeAudioBridge.TELEMETRY_WAVEFORM_SIZE)

    var rpm by mutableFloatStateOf(0f)
        private set
    var load by mutableFloatStateOf(0f)
        private set
    var gear by mutableIntStateOf(0)
        private set
    var revLimit by mutableStateOf(false)
        private set
    var backfire by mutableStateOf(false)
        private set

    fun refresh(handle: Long) {
        if (handle == 0L) return
        NativeAudioBridge.nativeReadTelemetry(handle, raw)
        rpm = raw[NativeAudioBridge.TELEMETRY_RPM]
        load = raw[NativeAudioBridge.TELEMETRY_LOAD].coerceIn(0f, 1f)
        gear = raw[NativeAudioBridge.TELEMETRY_GEAR].toInt()
        revLimit = raw[NativeAudioBridge.TELEMETRY_REV_LIMIT] > 0.5f
        backfire = raw[NativeAudioBridge.TELEMETRY_BACKFIRE] > 0.5f
        raw.copyInto(
            destination = waveform,
            destinationOffset = 0,
            startIndex = NativeAudioBridge.TELEMETRY_WAVEFORM_OFFSET,
            endIndex = NativeAudioBridge.TELEMETRY_WAVEFORM_OFFSET + NativeAudioBridge.TELEMETRY_WAVEFORM_SIZE,
        )
    }
}
