package com.example.engine_note_sim.ui.dashboard

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.clickable
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.ModalBottomSheet
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.OutlinedTextFieldDefaults
import androidx.compose.material3.Slider
import androidx.compose.material3.SliderDefaults
import androidx.compose.material3.Surface
import androidx.compose.material3.Switch
import androidx.compose.material3.SwitchDefaults
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.material3.rememberModalBottomSheetState
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.tooling.preview.Preview
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.example.engine_note_sim.model.EngineConfig
import kotlin.math.abs
import kotlin.math.roundToInt

private val CYLINDER_OPTIONS = listOf(1, 2, 3, 4, 5, 6)

@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun TuningSheet(
    config: EngineConfig,
    onConfigChange: ((EngineConfig) -> EngineConfig) -> Unit,
    onDismiss: () -> Unit,
    modifier: Modifier = Modifier,
) {
    ModalBottomSheet(
        onDismissRequest = onDismiss,
        sheetState = rememberModalBottomSheetState(skipPartiallyExpanded = true),
        modifier = modifier,
        containerColor = DashboardPalette.Panel,
    ) {
        TuningSheetContent(
            config = config,
            onConfigChange = onConfigChange,
        )
    }
}

@Composable
fun TuningSheetContent(
    config: EngineConfig,
    onConfigChange: ((EngineConfig) -> EngineConfig) -> Unit,
    modifier: Modifier = Modifier,
) {
    val crankPresets = remember(config.cylinders) { EngineConfig.crankPresetsFor(config.cylinders) }
    val changeState = rememberUpdatedState(onConfigChange)

    LazyColumn(
        modifier = modifier
            .fillMaxWidth()
            .navigationBarsPadding(),
        contentPadding = PaddingValues(horizontal = 20.dp, vertical = 16.dp),
        verticalArrangement = Arrangement.spacedBy(16.dp),
    ) {
        item(key = "title") {
            Text(
                text = "引擎調校",
                color = DashboardPalette.TextPrimary,
                fontSize = 20.sp,
                fontWeight = FontWeight.Bold,
            )
        }

        // ---- 0. 車款排氣預設 ----
        item(key = "hdr_profiles") { GroupHeader("車款音色預設（GSX-R 系列參考）") }

        item(key = "profiles") {
            Row(
                modifier = Modifier
                    .fillMaxWidth()
                    .horizontalScroll(rememberScrollState()),
                horizontalArrangement = Arrangement.spacedBy(8.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                EngineConfig.EXHAUST_PROFILES.forEach { profile ->
                    val matches = profile.apply(config) == config
                    ToggleChip(
                        label = profile.label,
                        selected = matches,
                        onClick = { changeState.value(profile.apply) },
                    )
                }
            }
        }

        item(key = "div_0") { HorizontalDivider(color = DashboardPalette.PanelBorder) }

        // ---- 1. 引擎基礎 ----
        item(key = "hdr_base") { GroupHeader("引擎本體") }

        item(key = "cylinders") {
            TuningSection(title = "汽缸數（引擎本體）") {
                CYLINDER_OPTIONS.forEach { count ->
                    ToggleChip(
                        label = count.toString(),
                        selected = config.cylinders == count,
                        onClick = { changeState.value { it.copy(cylinders = count) } },
                    )
                }
            }
        }

        item(key = "crank") {
            TuningSection(title = "曲軸（點火間隔角）") {
                crankPresets.forEach { preset ->
                    ToggleChip(
                        label = preset.label,
                        selected = config.crankPreset.id == preset.id,
                        onClick = { changeState.value { it.copy(crankPresetId = preset.id) } },
                    )
                }
            }
        }

        item(key = "idle_rpm") {
            NumericTuningSlider(
                title = "怠速馬達／節氣門止擋",
                value = config.idleRpm,
                valueRange = EngineConfig.MIN_IDLE_RPM..EngineConfig.MAX_IDLE_RPM,
                unit = "RPM",
                isInteger = true,
                formatValue = { "${it.roundToInt()} RPM" },
                onValueChange = { value ->
                    changeState.value {
                        it.copy(
                            idleRpm = value.coerceIn(
                                EngineConfig.MIN_IDLE_RPM,
                                EngineConfig.MAX_IDLE_RPM,
                            ),
                        )
                    }
                },
            )
        }

        item(key = "redline_rpm") {
            NumericTuningSlider(
                title = "ECU 斷油轉速",
                value = config.redlineRpm,
                valueRange = EngineConfig.MIN_REDLINE_RPM..EngineConfig.MAX_REDLINE_RPM,
                unit = "RPM",
                isInteger = true,
                formatValue = { "${it.roundToInt()} RPM" },
                onValueChange = { value ->
                    changeState.value {
                        it.copy(
                            redlineRpm = value.coerceIn(
                                EngineConfig.MIN_REDLINE_RPM,
                                EngineConfig.MAX_REDLINE_RPM,
                            ),
                        )
                    }
                },
            )
        }

        item(key = "default_gear") {
            TuningSection(title = "變速箱（起始檔位）") {
                for (gear in EngineConfig.MIN_GEAR..EngineConfig.MAX_GEAR) {
                    ToggleChip(
                        label = gear.toString(),
                        selected = config.defaultGear == gear,
                        onClick = { changeState.value { it.copy(defaultGear = gear) } },
                    )
                }
            }
        }

        item(key = "div_1") { HorizontalDivider(color = DashboardPalette.PanelBorder) }

        // ---- 2. 駕駛體感 ----
        item(key = "hdr_feel") { GroupHeader("傳動與操駕") }

        item(key = "rev_response") {
            NumericTuningSlider(
                title = "飛輪／曲軸慣性",
                hint = "← 沉穩重飛輪 ｜ 輕快高轉速 →",
                value = config.revResponse * 100f,
                valueRange = 0f..100f,
                unit = "%",
                isInteger = true,
                formatValue = { "${it.roundToInt()}%" },
                onValueChange = { pct ->
                    changeState.value { it.copy(revResponse = (pct / 100f).coerceIn(0f, 1f)) }
                },
            )
        }

        item(key = "engine_brake") {
            NumericTuningSlider(
                title = "離合器／後輪檔煞",
                hint = "← 滑順滑行 ｜ 強烈檔煞 →",
                value = config.engineBrakeIntensity * 100f,
                valueRange = 0f..100f,
                unit = "%",
                isInteger = true,
                formatValue = { "${it.roundToInt()}%" },
                onValueChange = { pct ->
                    changeState.value { it.copy(engineBrakeIntensity = (pct / 100f).coerceIn(0f, 1f)) }
                },
            )
        }

        item(key = "rev_limit_hz") {
            NumericTuningSlider(
                title = "ECU 點火線圈（斷油頻率）",
                hint = "← 緩慢噠噠 ｜ 急促連擊 →",
                value = config.revLimitFreqHz,
                valueRange = EngineConfig.MIN_REV_LIMIT_FREQ_HZ..EngineConfig.MAX_REV_LIMIT_FREQ_HZ,
                unit = "Hz",
                isInteger = false,
                formatValue = { "${(it * 10f).roundToInt() / 10f} Hz" },
                onValueChange = { value ->
                    changeState.value {
                        it.copy(
                            revLimitFreqHz = value.coerceIn(
                                EngineConfig.MIN_REV_LIMIT_FREQ_HZ,
                                EngineConfig.MAX_REV_LIMIT_FREQ_HZ,
                            ),
                        )
                    }
                },
            )
        }

        item(key = "div_2") { HorizontalDivider(color = DashboardPalette.PanelBorder) }

        // ---- 3. 燃燒與排氣 ----
        item(key = "hdr_exhaust") { GroupHeader("進氣與排氣管路") }

        item(key = "howl") {
            NumericTuningSlider(
                title = "頭中段集合管（高轉嘶吼）",
                hint = "← 溫潤收斂 ｜ GSX-R 金屬咆哮 →",
                value = config.highRpmHowl * 100f,
                valueRange = 0f..100f,
                unit = "%",
                isInteger = true,
                formatValue = { "${it.roundToInt()}%" },
                onValueChange = { pct ->
                    changeState.value { it.copy(highRpmHowl = (pct / 100f).coerceIn(0f, 1f)) }
                },
            )
        }

        item(key = "intake_roar") {
            NumericTuningSlider(
                title = "空濾盒／集氣箱（進氣吼聲）",
                hint = "← 內斂安靜 ｜ 大開油門集氣箱吼聲 →",
                value = config.intakeRoar * 100f,
                valueRange = 0f..100f,
                unit = "%",
                isInteger = true,
                formatValue = { "${it.roundToInt()}%" },
                onValueChange = { pct ->
                    changeState.value { it.copy(intakeRoar = (pct / 100f).coerceIn(0f, 1f)) }
                },
            )
        }

        item(key = "exhaust_bass") {
            NumericTuningSlider(
                title = "尾段消音桶（低頻渾厚）",
                hint = "← 清亮 600cc ｜ 渾厚 1000cc →",
                value = config.exhaustBass * 100f,
                valueRange = 0f..100f,
                unit = "%",
                isInteger = true,
                formatValue = { "${it.roundToInt()}%" },
                onValueChange = { pct ->
                    changeState.value { it.copy(exhaustBass = (pct / 100f).coerceIn(0f, 1f)) }
                },
            )
        }

        item(key = "crispness") {
            NumericTuningSlider(
                title = "燃燒室／火星塞（爆燃脆感）",
                hint = "← 圓潤低鳴 ｜ 尖銳爆裂 →",
                value = config.combustionCrispness * 100f,
                valueRange = 0f..100f,
                unit = "%",
                isInteger = true,
                formatValue = { "${it.roundToInt()}%" },
                onValueChange = { pct ->
                    changeState.value { it.copy(combustionCrispness = (pct / 100f).coerceIn(0f, 1f)) }
                },
            )
        }

        item(key = "flow") {
            NumericTuningSlider(
                title = "排氣中段（排氣氣流聲）",
                hint = "← 乾淨脈衝 ｜ 強勁氣流噪聲 →",
                value = config.exhaustFlow * 100f,
                valueRange = 0f..100f,
                unit = "%",
                isInteger = true,
                formatValue = { "${it.roundToInt()}%" },
                onValueChange = { pct ->
                    changeState.value { it.copy(exhaustFlow = (pct / 100f).coerceIn(0f, 1f)) }
                },
            )
        }

        item(key = "thickness") {
            NumericTuningSlider(
                title = "尾段出口（明暗厚薄）",
                hint = "← 低沉厚實 ｜ 清亮尖銳 →",
                value = config.toneThickness * 100f,
                valueRange = 0f..100f,
                unit = "%",
                isInteger = true,
                formatValue = { "${it.roundToInt()}%" },
                onValueChange = { pct ->
                    changeState.value { it.copy(toneThickness = (pct / 100f).coerceIn(0f, 1f)) }
                },
            )
        }

        item(key = "exhaust_freq") {
            NumericTuningSlider(
                title = "頭段管徑（粗管低↔細管高）",
                hint = "← 粗管低沉 (55 Hz) ｜ 細管高亢 (200 Hz) →",
                value = config.exhaustFreqHz,
                valueRange = EngineConfig.MIN_EXHAUST_FREQ_HZ..EngineConfig.MAX_EXHAUST_FREQ_HZ,
                unit = "Hz",
                isInteger = true,
                formatValue = { "${it.roundToInt()} Hz" },
                onValueChange = { value ->
                    changeState.value {
                        it.copy(
                            exhaustFreqHz = value.coerceIn(
                                EngineConfig.MIN_EXHAUST_FREQ_HZ,
                                EngineConfig.MAX_EXHAUST_FREQ_HZ,
                            ),
                        )
                    }
                },
            )
        }

        item(key = "exhaust_res") {
            NumericTuningSlider(
                title = "排氣管桶身（金屬共鳴）",
                hint = "← 悶實安靜 ｜ 空管金屬感 →",
                value = config.exhaustResonance * 100f,
                valueRange = 0f..100f,
                unit = "%",
                isInteger = true,
                formatValue = { "${it.roundToInt()}%" },
                onValueChange = { pct ->
                    changeState.value { it.copy(exhaustResonance = (pct / 100f).coerceIn(0f, 1f)) }
                },
            )
        }

        item(key = "exhaust_open") {
            NumericTuningSlider(
                title = "消音塞／排氣閥門（開放度）",
                hint = "← 原廠抑制 ｜ 直通全開 →",
                value = config.exhaustOpenness * 100f,
                valueRange = 0f..100f,
                unit = "%",
                isInteger = true,
                formatValue = { "${it.roundToInt()}%" },
                onValueChange = { pct ->
                    changeState.value { it.copy(exhaustOpenness = (pct / 100f).coerceIn(0f, 1f)) }
                },
            )
        }

        item(key = "div_3") { HorizontalDivider(color = DashboardPalette.PanelBorder) }

        // ---- 4. 回火設定 ----
        item(key = "hdr_backfire") { GroupHeader("尾段回火系統") }

        item(key = "backfire_switch") {
            SwitchRow(
                title = if (config.backfireEnabled) "二次進氣／尾段回火（開啟）" else "二次進氣／尾段回火（關閉）",
                checked = config.backfireEnabled,
                onCheckedChange = { enabled ->
                    changeState.value { it.copy(backfireEnabled = enabled) }
                },
            )
        }

        if (config.backfireEnabled) {
            item(key = "bf_freq") {
                NumericTuningSlider(
                    title = "尾段回火（觸發頻率）",
                    hint = "← 偶爾回火 ｜ 頻繁連爆 →",
                    value = config.backfireFrequency * 100f,
                    valueRange = 0f..100f,
                    unit = "%",
                    isInteger = true,
                    formatValue = { "${it.roundToInt()}%" },
                    onValueChange = { pct ->
                        changeState.value { it.copy(backfireFrequency = (pct / 100f).coerceIn(0f, 1f)) }
                    },
                )
            }

            item(key = "bf_int") {
                NumericTuningSlider(
                    title = "尾段回火（爆音強度）",
                    hint = "← 溫和收油 ｜ 炸街爆音 →",
                    value = config.backfireIntensity * 100f,
                    valueRange = 0f..100f,
                    unit = "%",
                    isInteger = true,
                    formatValue = { "${it.roundToInt()}%" },
                    onValueChange = { pct ->
                        changeState.value { it.copy(backfireIntensity = (pct / 100f).coerceIn(0f, 1f)) }
                    },
                )
            }

            item(key = "bf_tone") {
                NumericTuningSlider(
                    title = "尾段出口（回火音色）",
                    hint = "← 悶響低爆 (420 Hz) ｜ 脆爆尖響 (1800 Hz) →",
                    value = config.backfireTone * 100f,
                    valueRange = 0f..100f,
                    unit = "%",
                    isInteger = true,
                    formatValue = { "${it.roundToInt()}%" },
                    onValueChange = { pct ->
                        changeState.value { it.copy(backfireTone = (pct / 100f).coerceIn(0f, 1f)) }
                    },
                )
            }

            item(key = "bf_pops") {
                NumericTuningSlider(
                    title = "排氣尾段（連發上限）",
                    value = config.backfireMaxPops.toFloat(),
                    valueRange = EngineConfig.MIN_BACKFIRE_MAX_POPS.toFloat()..EngineConfig.MAX_BACKFIRE_MAX_POPS.toFloat(),
                    unit = "發",
                    isInteger = true,
                    steps = 3,
                    formatValue = { "${it.roundToInt()} 發" },
                    onValueChange = { value ->
                        changeState.value {
                            it.copy(
                                backfireMaxPops = value.roundToInt().coerceIn(
                                    EngineConfig.MIN_BACKFIRE_MAX_POPS,
                                    EngineConfig.MAX_BACKFIRE_MAX_POPS,
                                ),
                            )
                        }
                    },
                )
            }
        }
    }
}

@Composable
private fun GroupHeader(title: String) {
    Text(
        text = title,
        color = DashboardPalette.Cyan,
        fontSize = 13.sp,
        fontWeight = FontWeight.Bold,
        letterSpacing = 1.sp,
    )
}

@Composable
private fun SwitchRow(
    title: String,
    checked: Boolean,
    onCheckedChange: (Boolean) -> Unit,
) {
    Row(
        modifier = Modifier.fillMaxWidth(),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.SpaceBetween,
    ) {
        Text(
            text = title,
            color = DashboardPalette.TextSecondary,
            fontSize = 13.sp,
            fontWeight = FontWeight.SemiBold,
        )
        Switch(
            checked = checked,
            onCheckedChange = onCheckedChange,
            colors = SwitchDefaults.colors(
                checkedThumbColor = DashboardPalette.Panel,
                checkedTrackColor = DashboardPalette.Accent,
                uncheckedThumbColor = DashboardPalette.TextSecondary,
                uncheckedTrackColor = DashboardPalette.Background,
                uncheckedBorderColor = DashboardPalette.PanelBorder,
            ),
        )
    }
}

@Composable
fun NumericTuningSlider(
    title: String,
    value: Float,
    valueRange: ClosedFloatingPointRange<Float>,
    unit: String,
    isInteger: Boolean,
    formatValue: (Float) -> String,
    onValueChange: (Float) -> Unit,
    modifier: Modifier = Modifier,
    hint: String? = null,
    steps: Int = 0,
) {
    var showDialog by remember { mutableStateOf(false) }
    var isDragging by remember { mutableStateOf(false) }
    var localValue by remember { mutableFloatStateOf(value.coerceIn(valueRange.start, valueRange.endInclusive)) }
    var lastEmitted by remember { mutableFloatStateOf(value) }
    val callbackState = rememberUpdatedState(onValueChange)

    LaunchedEffect(value, isDragging) {
        if (!isDragging) {
            localValue = value.coerceIn(valueRange.start, valueRange.endInclusive)
            lastEmitted = value
        }
    }

    val minEmitDelta = if (isInteger) 0.5f else 0.08f

    Column(
        modifier = modifier.fillMaxWidth(),
        verticalArrangement = Arrangement.spacedBy(2.dp),
    ) {
        Text(
            text = title,
            color = DashboardPalette.TextSecondary,
            fontSize = 13.sp,
            fontWeight = FontWeight.SemiBold,
        )
        Row(
            modifier = Modifier.fillMaxWidth(),
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.SpaceBetween,
        ) {
            Slider(
                value = localValue,
                onValueChange = { next ->
                    isDragging = true
                    localValue = next
                    if (abs(next - lastEmitted) >= minEmitDelta) {
                        lastEmitted = next
                        callbackState.value(next)
                    }
                },
                onValueChangeFinished = {
                    isDragging = false
                    lastEmitted = localValue
                    callbackState.value(localValue)
                },
                valueRange = valueRange,
                steps = steps,
                colors = SliderDefaults.colors(
                    thumbColor = DashboardPalette.Accent,
                    activeTrackColor = DashboardPalette.Accent,
                    inactiveTrackColor = DashboardPalette.PanelBorder,
                    activeTickColor = DashboardPalette.Panel,
                    inactiveTickColor = DashboardPalette.TextSecondary,
                ),
                modifier = Modifier.weight(1f),
            )
            Surface(
                shape = RoundedCornerShape(8.dp),
                color = DashboardPalette.Background,
                border = BorderStroke(1.dp, DashboardPalette.PanelBorder),
                modifier = Modifier
                    .padding(start = 10.dp)
                    .clickable { showDialog = true },
            ) {
                Text(
                    text = formatValue(localValue),
                    color = DashboardPalette.Accent,
                    fontSize = 13.sp,
                    fontWeight = FontWeight.SemiBold,
                    textAlign = TextAlign.End,
                    modifier = Modifier.padding(horizontal = 10.dp, vertical = 6.dp),
                )
            }
        }
        if (hint != null) {
            Text(
                text = hint,
                color = DashboardPalette.TextSecondary.copy(alpha = 0.8f),
                fontSize = 11.sp,
            )
        }
    }

    if (showDialog) {
        NumericInputDialog(
            title = title,
            initialValue = localValue,
            valueRange = valueRange,
            unit = unit,
            isInteger = isInteger,
            onDismiss = { showDialog = false },
            onConfirm = { parsed ->
                localValue = parsed
                lastEmitted = parsed
                callbackState.value(parsed)
                showDialog = false
            },
        )
    }
}

@Composable
private fun NumericInputDialog(
    title: String,
    initialValue: Float,
    valueRange: ClosedFloatingPointRange<Float>,
    unit: String,
    isInteger: Boolean,
    onDismiss: () -> Unit,
    onConfirm: (Float) -> Unit,
) {
    val initialText = if (isInteger) {
        initialValue.roundToInt().toString()
    } else {
        ((initialValue * 10f).roundToInt() / 10f).toString()
    }
    var text by remember(initialText) { mutableStateOf(initialText) }
    var errorMessage by remember { mutableStateOf<String?>(null) }

    val rangeText = if (isInteger) {
        "${valueRange.start.roundToInt()}–${valueRange.endInclusive.roundToInt()} $unit"
    } else {
        "${valueRange.start}–${valueRange.endInclusive} $unit"
    }

    AlertDialog(
        onDismissRequest = onDismiss,
        containerColor = DashboardPalette.Panel,
        title = {
            Text(
                text = "輸入$title",
                color = DashboardPalette.TextPrimary,
                fontSize = 17.sp,
                fontWeight = FontWeight.Bold,
            )
        },
        text = {
            Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                Text(
                    text = "允許範圍：$rangeText",
                    color = DashboardPalette.TextSecondary,
                    fontSize = 12.sp,
                )
                OutlinedTextField(
                    value = text,
                    onValueChange = { input ->
                        text = input
                        errorMessage = null
                    },
                    singleLine = true,
                    isError = errorMessage != null,
                    supportingText = errorMessage?.let { msg ->
                        { Text(text = msg, color = DashboardPalette.ShiftRed) }
                    },
                    suffix = { Text(text = unit, color = DashboardPalette.TextSecondary) },
                    keyboardOptions = KeyboardOptions(
                        keyboardType = if (isInteger) KeyboardType.Number else KeyboardType.Decimal,
                    ),
                    colors = OutlinedTextFieldDefaults.colors(
                        focusedBorderColor = DashboardPalette.Accent,
                        unfocusedBorderColor = DashboardPalette.PanelBorder,
                        focusedTextColor = DashboardPalette.TextPrimary,
                        unfocusedTextColor = DashboardPalette.TextPrimary,
                        cursorColor = DashboardPalette.Accent,
                    ),
                    modifier = Modifier.fillMaxWidth(),
                )
            }
        },
        confirmButton = {
            TextButton(
                onClick = {
                    val trimmed = text.trim()
                    val parsed = trimmed.toFloatOrNull()
                    when {
                        parsed == null -> errorMessage = "請輸入有效數字"
                        parsed < valueRange.start || parsed > valueRange.endInclusive ->
                            errorMessage = "數值需介於 $rangeText"
                        else -> onConfirm(parsed)
                    }
                },
            ) {
                Text(text = "套用", color = DashboardPalette.Accent, fontWeight = FontWeight.Bold)
            }
        },
        dismissButton = {
            TextButton(onClick = onDismiss) {
                Text(text = "取消", color = DashboardPalette.TextSecondary)
            }
        },
    )
}

@Composable
private fun TuningSection(
    title: String,
    content: @Composable () -> Unit,
) {
    Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
        Text(
            text = title,
            color = DashboardPalette.TextSecondary,
            fontSize = 13.sp,
            fontWeight = FontWeight.SemiBold,
        )
        Row(
            horizontalArrangement = Arrangement.spacedBy(8.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            content()
        }
    }
}

@Composable
private fun ToggleChip(
    label: String,
    selected: Boolean,
    onClick: () -> Unit,
    modifier: Modifier = Modifier,
) {
    Surface(
        onClick = onClick,
        modifier = modifier,
        shape = RoundedCornerShape(10.dp),
        color = if (selected) DashboardPalette.Accent.copy(alpha = 0.22f) else DashboardPalette.Background,
        border = BorderStroke(1.dp, if (selected) DashboardPalette.Accent else DashboardPalette.PanelBorder),
    ) {
        Text(
            text = label,
            color = if (selected) DashboardPalette.Accent else DashboardPalette.TextPrimary,
            fontSize = 14.sp,
            fontWeight = FontWeight.SemiBold,
            textAlign = TextAlign.Center,
            modifier = Modifier.padding(horizontal = 14.dp, vertical = 9.dp),
        )
    }
}

@Preview(showBackground = true, backgroundColor = 0xFF121722, widthDp = 390, heightDp = 1380)
@Composable
private fun TuningSheetContentPreview() {
    TuningSheetContent(
        config = EngineConfig(),
        onConfigChange = {},
    )
}
