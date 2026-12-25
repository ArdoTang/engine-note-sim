package com.example.engine_note_sim.model

data class CrankPreset(
    val id: String,
    val label: String,
    val anglesDeg: FloatArray,
)

data class ExhaustProfile(
    val id: String,
    val label: String,
    val apply: (EngineConfig) -> EngineConfig,
)

data class EngineConfig(
    val cylinders: Int = 4,
    val crankPresetId: String = "c4_180",
    val defaultGear: Int = 1,
    val ignitionEnabled: Boolean = true,
    val redlineRpm: Float = 14000f,
    val idleRpm: Float = 1350f,
    val revResponse: Float = 0.55f,
    val engineBrakeIntensity: Float = 0.50f,
    val revLimitFreqHz: Float = 17f,
    val combustionCrispness: Float = 0.65f,
    val exhaustFlow: Float = 0.42f,
    val toneThickness: Float = 0.60f,
    val exhaustFreqHz: Float = 118f,
    val exhaustResonance: Float = 0.58f,
    val exhaustOpenness: Float = 0.72f,
    val highRpmHowl: Float = 0.72f,
    val intakeRoar: Float = 0.55f,
    val exhaustBass: Float = 0.60f,
    val backfireEnabled: Boolean = true,
    val backfireFrequency: Float = 0.48f,
    val backfireIntensity: Float = 0.45f,
    val backfireTone: Float = 0.55f,
    val backfireMaxPops: Int = 3,
) {
    val cycleAngleDeg: Int get() = 720

    val crankPreset: CrankPreset
        get() {
            val presets = crankPresetsFor(cylinders)
            return presets.firstOrNull { it.id == crankPresetId } ?: presets.first()
        }

    val ignitionAngles: FloatArray
        get() = crankPreset.anglesDeg

    companion object {
        const val MIN_CYLINDERS = 1
        const val MAX_CYLINDERS = 6
        const val MIN_GEAR = 1
        const val MAX_GEAR = 6
        const val MIN_REDLINE_RPM = 4000f
        const val MAX_REDLINE_RPM = 20000f
        const val MIN_IDLE_RPM = 900f
        const val MAX_IDLE_RPM = 2500f
        const val MIN_REV_LIMIT_FREQ_HZ = 10f
        const val MAX_REV_LIMIT_FREQ_HZ = 25f
        const val MIN_EXHAUST_FREQ_HZ = 55f
        const val MAX_EXHAUST_FREQ_HZ = 200f
        const val MIN_BACKFIRE_MAX_POPS = 1
        const val MAX_BACKFIRE_MAX_POPS = 5

        private val PRESETS_BY_CYLINDERS: Map<Int, List<CrankPreset>> = mapOf(
            1 to listOf(CrankPreset("c1_720", "720° 單缸", floatArrayOf(0f))),
            2 to listOf(
                CrankPreset("c2_180", "180°", floatArrayOf(0f, 180f)),
                CrankPreset("c2_270", "270°", floatArrayOf(0f, 270f)),
                CrankPreset("c2_360", "360°", floatArrayOf(0f, 360f)),
            ),
            3 to listOf(
                CrankPreset("c3_120", "120° 等間隔", floatArrayOf(0f, 240f, 480f)),
                CrankPreset("c3_tplane", "T-plane", floatArrayOf(0f, 180f, 450f)),
            ),
            4 to listOf(
                CrankPreset("c4_180", "180° 直四", floatArrayOf(0f, 180f, 360f, 540f)),
                CrankPreset("c4_cross", "十字曲軸", floatArrayOf(0f, 270f, 450f, 540f)),
            ),
            5 to listOf(CrankPreset("c5_144", "144° 等間隔", floatArrayOf(0f, 144f, 288f, 432f, 576f))),
            6 to listOf(CrankPreset("c6_120", "120° 等間隔", floatArrayOf(0f, 120f, 240f, 360f, 480f, 600f))),
        )

        // Inspired by the Suzuki GSX-R lineup acoustic progression (150 / 8R / 600 / 1000).
        val EXHAUST_PROFILES: List<ExhaustProfile> = listOf(
            ExhaustProfile("gsxr150", "GSX-R150") { cfg ->
                cfg.copy(
                    cylinders = 1,
                    crankPresetId = "c1_720",
                    idleRpm = 1600f,
                    redlineRpm = 11500f,
                    revResponse = 0.62f,
                    engineBrakeIntensity = 0.55f,
                    combustionCrispness = 0.72f,
                    exhaustFlow = 0.35f,
                    toneThickness = 0.58f,
                    exhaustFreqHz = 148f,
                    exhaustResonance = 0.42f,
                    exhaustOpenness = 0.70f,
                    highRpmHowl = 0.42f,
                    intakeRoar = 0.45f,
                    exhaustBass = 0.48f,
                    backfireEnabled = true,
                    backfireFrequency = 0.40f,
                    backfireIntensity = 0.35f,
                    backfireTone = 0.65f,
                    backfireMaxPops = 2,
                )
            },
            ExhaustProfile("gsx8r", "GSX-8R") { cfg ->
                cfg.copy(
                    cylinders = 2,
                    crankPresetId = "c2_270",
                    idleRpm = 1300f,
                    redlineRpm = 10000f,
                    revResponse = 0.58f,
                    engineBrakeIntensity = 0.58f,
                    combustionCrispness = 0.68f,
                    exhaustFlow = 0.38f,
                    toneThickness = 0.44f,
                    exhaustFreqHz = 96f,
                    exhaustResonance = 0.54f,
                    exhaustOpenness = 0.68f,
                    highRpmHowl = 0.52f,
                    intakeRoar = 0.50f,
                    exhaustBass = 0.78f,
                    backfireEnabled = true,
                    backfireFrequency = 0.52f,
                    backfireIntensity = 0.48f,
                    backfireTone = 0.42f,
                    backfireMaxPops = 3,
                )
            },
            ExhaustProfile("gsxr600", "GSX-R600") { cfg ->
                cfg.copy(
                    cylinders = 4,
                    crankPresetId = "c4_180",
                    idleRpm = 1350f,
                    redlineRpm = 15500f,
                    revResponse = 0.68f,
                    engineBrakeIntensity = 0.48f,
                    revLimitFreqHz = 18.5f,
                    combustionCrispness = 0.70f,
                    exhaustFlow = 0.42f,
                    toneThickness = 0.72f,
                    exhaustFreqHz = 136f,
                    exhaustResonance = 0.64f,
                    exhaustOpenness = 0.78f,
                    highRpmHowl = 0.88f,
                    intakeRoar = 0.62f,
                    exhaustBass = 0.42f,
                    backfireEnabled = true,
                    backfireFrequency = 0.45f,
                    backfireIntensity = 0.40f,
                    backfireTone = 0.68f,
                    backfireMaxPops = 3,
                )
            },
            ExhaustProfile("gsxr1000", "GSX-R1000") { cfg ->
                cfg.copy(
                    cylinders = 4,
                    crankPresetId = "c4_180",
                    idleRpm = 1250f,
                    redlineRpm = 14500f,
                    revResponse = 0.78f,
                    engineBrakeIntensity = 0.52f,
                    revLimitFreqHz = 17.5f,
                    combustionCrispness = 0.74f,
                    exhaustFlow = 0.46f,
                    toneThickness = 0.56f,
                    exhaustFreqHz = 104f,
                    exhaustResonance = 0.62f,
                    exhaustOpenness = 0.82f,
                    highRpmHowl = 0.80f,
                    intakeRoar = 0.68f,
                    exhaustBass = 0.76f,
                    backfireEnabled = true,
                    backfireFrequency = 0.55f,
                    backfireIntensity = 0.56f,
                    backfireTone = 0.50f,
                    backfireMaxPops = 4,
                )
            },
        )

        fun crankPresetsFor(cylinders: Int): List<CrankPreset> {
            val safe = cylinders.coerceIn(MIN_CYLINDERS, MAX_CYLINDERS)
            return PRESETS_BY_CYLINDERS[safe] ?: PRESETS_BY_CYLINDERS.getValue(4)
        }
    }
}
