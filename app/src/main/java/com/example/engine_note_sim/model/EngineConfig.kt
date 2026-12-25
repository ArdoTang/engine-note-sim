package com.example.engine_note_sim.model

import com.example.engine_note_sim.audio.NativeAudioBridge

enum class ExhaustType(val nativeId: Int, val label: String) {
    STOCK(NativeAudioBridge.EXHAUST_STOCK, "原廠"),
    SPORT(NativeAudioBridge.EXHAUST_SPORT, "運動"),
    STRAIGHT_PIPE(NativeAudioBridge.EXHAUST_STRAIGHT, "直通"),
    TURBO(NativeAudioBridge.EXHAUST_TURBO, "渦輪"),
}

data class EngineConfig(
    val cylinders: Int = 4,
    val twoStroke: Boolean = false,
    val ignitionAngleDeg: Int = 0,
    val exhaustType: ExhaustType = ExhaustType.STOCK,
    val defaultGear: Int = 1,
    val ignitionEnabled: Boolean = true,
    val redlineRpm: Float = 8000f,
) {
    val cycleAngleDeg: Int get() = if (twoStroke) 360 else 720

    val ignitionAngles: FloatArray
        get() {
            val count = cylinders.coerceIn(MIN_CYLINDERS, MAX_CYLINDERS)
            val cycle = cycleAngleDeg.toFloat()
            val spacing = cycle / count
            return FloatArray(count) { index ->
                val angle = (index * spacing + ignitionAngleDeg) % cycle
                if (angle < 0f) angle + cycle else angle
            }
        }

    companion object {
        const val MIN_CYLINDERS = 1
        const val MAX_CYLINDERS = 12
        const val MIN_GEAR = 1
        const val MAX_GEAR = 6
        const val MIN_REDLINE_RPM = 4000f
        const val MAX_REDLINE_RPM = 12000f
        const val MIN_IGNITION_ANGLE_DEG = -60
        const val MAX_IGNITION_ANGLE_DEG = 60
    }
}
