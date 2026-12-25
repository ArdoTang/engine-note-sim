package com.example.engine_note_sim.ui.dashboard

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.FilledTonalButton
import androidx.compose.material3.ModalBottomSheet
import androidx.compose.material3.Slider
import androidx.compose.material3.SliderDefaults
import androidx.compose.material3.Surface
import androidx.compose.material3.Switch
import androidx.compose.material3.SwitchDefaults
import androidx.compose.material3.Text
import androidx.compose.material3.rememberModalBottomSheetState
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.tooling.preview.Preview
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.example.engine_note_sim.model.EngineConfig
import com.example.engine_note_sim.model.ExhaustType
import kotlin.math.roundToInt

private val CYLINDER_OPTIONS = listOf(1, 2, 3, 4, 5, 6, 8, 10, 12)
private const val IGNITION_ANGLE_STEP = 5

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
    Column(
        modifier = modifier
            .fillMaxWidth()
            .verticalScroll(rememberScrollState())
            .navigationBarsPadding()
            .padding(20.dp),
        verticalArrangement = Arrangement.spacedBy(18.dp),
    ) {
        Text(
            text = "引擎調校",
            color = DashboardPalette.TextPrimary,
            fontSize = 20.sp,
            fontWeight = FontWeight.Bold,
        )

        TuningSection(title = "汽缸數") {
            Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                CYLINDER_OPTIONS.chunked(5).forEach { rowItems ->
                    Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                        rowItems.forEach { count ->
                            ToggleChip(
                                label = count.toString(),
                                selected = config.cylinders == count,
                                onClick = { onConfigChange { it.copy(cylinders = count) } },
                            )
                        }
                    }
                }
            }
        }

        TuningSection(title = "衝程") {
            ToggleChip(
                label = "四衝程",
                selected = !config.twoStroke,
                onClick = { onConfigChange { it.copy(twoStroke = false) } },
            )
            ToggleChip(
                label = "二衝程",
                selected = config.twoStroke,
                onClick = { onConfigChange { it.copy(twoStroke = true) } },
            )
        }

        TuningSection(title = "點火角") {
            Row(
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.spacedBy(12.dp),
            ) {
                StepButton(
                    symbol = "−",
                    enabled = config.ignitionAngleDeg > EngineConfig.MIN_IGNITION_ANGLE_DEG,
                    onClick = {
                        onConfigChange {
                            it.copy(
                                ignitionAngleDeg = (it.ignitionAngleDeg - IGNITION_ANGLE_STEP)
                                    .coerceIn(EngineConfig.MIN_IGNITION_ANGLE_DEG, EngineConfig.MAX_IGNITION_ANGLE_DEG),
                            )
                        }
                    },
                )
                Text(
                    text = "${config.ignitionAngleDeg}°",
                    color = DashboardPalette.TextPrimary,
                    fontSize = 16.sp,
                    fontWeight = FontWeight.SemiBold,
                    textAlign = TextAlign.Center,
                    modifier = Modifier.width(64.dp),
                )
                StepButton(
                    symbol = "+",
                    enabled = config.ignitionAngleDeg < EngineConfig.MAX_IGNITION_ANGLE_DEG,
                    onClick = {
                        onConfigChange {
                            it.copy(
                                ignitionAngleDeg = (it.ignitionAngleDeg + IGNITION_ANGLE_STEP)
                                    .coerceIn(EngineConfig.MIN_IGNITION_ANGLE_DEG, EngineConfig.MAX_IGNITION_ANGLE_DEG),
                            )
                        }
                    },
                )
            }
        }

        TuningSection(title = "排氣管") {
            ExhaustType.entries.forEach { type ->
                ToggleChip(
                    label = type.label,
                    selected = config.exhaustType == type,
                    onClick = { onConfigChange { it.copy(exhaustType = type) } },
                )
            }
        }

        TuningSection(title = "紅線轉速") {
            Row(
                modifier = Modifier.fillMaxWidth(),
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.SpaceBetween,
            ) {
                Slider(
                    value = config.redlineRpm,
                    onValueChange = { value ->
                        onConfigChange {
                            it.copy(
                                redlineRpm = value.coerceIn(EngineConfig.MIN_REDLINE_RPM, EngineConfig.MAX_REDLINE_RPM),
                            )
                        }
                    },
                    valueRange = EngineConfig.MIN_REDLINE_RPM..EngineConfig.MAX_REDLINE_RPM,
                    steps = 7,
                    colors = SliderDefaults.colors(
                        thumbColor = DashboardPalette.Accent,
                        activeTrackColor = DashboardPalette.Accent,
                        inactiveTrackColor = DashboardPalette.PanelBorder,
                        activeTickColor = DashboardPalette.Panel,
                        inactiveTickColor = DashboardPalette.TextSecondary,
                    ),
                    modifier = Modifier.weight(1f),
                )
                Text(
                    text = "${config.redlineRpm.roundToInt()} RPM",
                    color = DashboardPalette.Accent,
                    fontSize = 14.sp,
                    fontWeight = FontWeight.SemiBold,
                    textAlign = TextAlign.End,
                    modifier = Modifier.padding(start = 12.dp),
                )
            }
        }

        TuningSection(title = "預設檔位") {
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                for (gear in EngineConfig.MIN_GEAR..EngineConfig.MAX_GEAR) {
                    ToggleChip(
                        label = gear.toString(),
                        selected = config.defaultGear == gear,
                        onClick = { onConfigChange { it.copy(defaultGear = gear) } },
                    )
                }
            }
        }

        TuningSection(title = "點火開關") {
            Switch(
                checked = config.ignitionEnabled,
                onCheckedChange = { enabled ->
                    onConfigChange { it.copy(ignitionEnabled = enabled) }
                },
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

@Composable
private fun StepButton(
    symbol: String,
    enabled: Boolean,
    onClick: () -> Unit,
) {
    FilledTonalButton(
        onClick = onClick,
        enabled = enabled,
        shape = RoundedCornerShape(10.dp),
        contentPadding = PaddingValues(0.dp),
        border = BorderStroke(1.dp, DashboardPalette.PanelBorder),
        colors = ButtonDefaults.filledTonalButtonColors(
            containerColor = DashboardPalette.Background,
            contentColor = DashboardPalette.TextPrimary,
            disabledContainerColor = DashboardPalette.Background.copy(alpha = 0.5f),
            disabledContentColor = DashboardPalette.TextSecondary.copy(alpha = 0.4f),
        ),
        modifier = Modifier.size(44.dp),
    ) {
        Text(text = symbol, fontSize = 20.sp, fontWeight = FontWeight.Bold)
    }
}

@Preview(showBackground = true, backgroundColor = 0xFF121722, widthDp = 390, heightDp = 760)
@Composable
private fun TuningSheetContentPreview() {
    TuningSheetContent(
        config = EngineConfig(),
        onConfigChange = {},
    )
}
