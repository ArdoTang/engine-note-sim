package com.example.engine_note_sim.ui.dashboard

import android.os.SystemClock
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawing
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.windowInsetsPadding
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.FilledTonalButton
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.runtime.snapshotFlow
import androidx.compose.runtime.withFrameNanos
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.hapticfeedback.HapticFeedbackType
import androidx.compose.ui.platform.LocalHapticFeedback
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.tooling.preview.Preview
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.example.engine_note_sim.EngineViewModel
import com.example.engine_note_sim.model.EngineConfig
import kotlinx.coroutines.flow.distinctUntilChanged
import kotlinx.coroutines.isActive
import kotlin.math.roundToInt
import kotlin.math.sin

@Composable
fun DashboardRoute(
    viewModel: EngineViewModel,
    modifier: Modifier = Modifier,
) {
    val config by viewModel.config.collectAsState()
    val gear by viewModel.gear.collectAsState()
    val telemetry = viewModel.telemetry
    var showTuning by rememberSaveable { mutableStateOf(false) }
    val haptic = LocalHapticFeedback.current

    LaunchedEffect(viewModel) {
        while (isActive) {
            withFrameNanos {
                viewModel.refreshTelemetry()
            }
        }
    }

    LaunchedEffect(viewModel) {
        var lastHapticAt = 0L
        snapshotFlow { telemetry.revLimit }
            .distinctUntilChanged()
            .collect { active ->
                val now = SystemClock.elapsedRealtime()
                if (active && now - lastHapticAt > 500L) {
                    lastHapticAt = now
                    haptic.performHapticFeedback(HapticFeedbackType.LongPress)
                }
            }
    }

    DashboardScreen(
        config = config,
        gear = gear,
        throttleProvider = { viewModel.throttle },
        rpmProvider = { telemetry.rpm },
        revLimitProvider = { telemetry.revLimit },
        backfireProvider = { telemetry.backfire },
        waveformProvider = { telemetry.waveform },
        onThrottleChange = viewModel::setThrottle,
        onShiftUp = {
            viewModel.shiftUp()
            haptic.performHapticFeedback(HapticFeedbackType.TextHandleMove)
        },
        onShiftDown = {
            viewModel.shiftDown()
            haptic.performHapticFeedback(HapticFeedbackType.TextHandleMove)
        },
        onToggleIgnition = {
            viewModel.updateConfig { it.copy(ignitionEnabled = !it.ignitionEnabled) }
            haptic.performHapticFeedback(HapticFeedbackType.TextHandleMove)
        },
        onOpenTuning = { showTuning = true },
        modifier = modifier,
    )

    if (showTuning) {
        TuningSheet(
            config = config,
            onConfigChange = viewModel::updateConfig,
            onDismiss = { showTuning = false },
        )
    }
}

@Composable
fun DashboardScreen(
    config: EngineConfig,
    gear: Int,
    throttleProvider: () -> Float,
    rpmProvider: () -> Float,
    revLimitProvider: () -> Boolean,
    backfireProvider: () -> Boolean,
    waveformProvider: () -> FloatArray,
    onThrottleChange: (Float) -> Unit,
    onShiftUp: () -> Unit,
    onShiftDown: () -> Unit,
    onToggleIgnition: () -> Unit,
    onOpenTuning: () -> Unit,
    modifier: Modifier = Modifier,
) {
    Box(
        modifier = modifier
            .fillMaxSize()
            .background(DashboardPalette.Background),
    ) {
        Column(
            modifier = Modifier
                .fillMaxSize()
                .windowInsetsPadding(WindowInsets.safeDrawing)
                .padding(horizontal = 16.dp, vertical = 8.dp),
            verticalArrangement = Arrangement.spacedBy(8.dp),
        ) {
            Row(
                modifier = Modifier.fillMaxWidth(),
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.SpaceBetween,
            ) {
                Column(modifier = Modifier.weight(1f)) {
                    Text(
                        text = "ENGINE NOTE SIM",
                        color = DashboardPalette.TextPrimary,
                        fontSize = 18.sp,
                        fontWeight = FontWeight.Bold,
                        letterSpacing = 1.5.sp,
                    )
                    Text(
                        text = "${config.cylinders}缸 · ${config.crankPreset.label} · 紅線 ${config.redlineRpm.roundToInt()} RPM",
                        color = DashboardPalette.TextSecondary,
                        fontSize = 11.sp,
                    )
                }
                Row(
                    horizontalArrangement = Arrangement.spacedBy(8.dp),
                    verticalAlignment = Alignment.CenterVertically,
                ) {
                    FilledTonalButton(
                        onClick = onToggleIgnition,
                        shape = RoundedCornerShape(10.dp),
                        border = BorderStroke(
                            1.dp,
                            if (config.ignitionEnabled) DashboardPalette.ShiftGreen else DashboardPalette.ShiftRed,
                        ),
                        contentPadding = PaddingValues(horizontal = 12.dp, vertical = 8.dp),
                        colors = ButtonDefaults.filledTonalButtonColors(
                            containerColor = if (config.ignitionEnabled) {
                                DashboardPalette.ShiftGreen.copy(alpha = 0.16f)
                            } else {
                                DashboardPalette.ShiftRed.copy(alpha = 0.14f)
                            },
                            contentColor = if (config.ignitionEnabled) {
                                DashboardPalette.ShiftGreen
                            } else {
                                DashboardPalette.ShiftRed
                            },
                        ),
                    ) {
                        Text(
                            text = if (config.ignitionEnabled) "點火 ON" else "熄火",
                            fontSize = 12.sp,
                            fontWeight = FontWeight.Bold,
                        )
                    }
                    FilledTonalButton(
                        onClick = onOpenTuning,
                        shape = RoundedCornerShape(10.dp),
                        border = BorderStroke(1.dp, DashboardPalette.PanelBorder),
                        contentPadding = PaddingValues(horizontal = 14.dp, vertical = 8.dp),
                        colors = ButtonDefaults.filledTonalButtonColors(
                            containerColor = DashboardPalette.Panel,
                            contentColor = DashboardPalette.Accent,
                        ),
                    ) {
                        Text(
                            text = "調校",
                            fontSize = 13.sp,
                            fontWeight = FontWeight.Bold,
                        )
                    }
                }
            }

            ShiftLights(
                rpmProvider = rpmProvider,
                redlineRpm = config.redlineRpm,
                modifier = Modifier.fillMaxWidth(),
            )

            Box(
                modifier = Modifier
                    .fillMaxWidth()
                    .weight(1f),
                contentAlignment = Alignment.Center,
            ) {
                Tachometer(
                    rpmProvider = rpmProvider,
                    redlineRpm = config.redlineRpm,
                    modifier = Modifier.fillMaxSize(),
                )
            }

            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.spacedBy(12.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                RpmReadout(
                    rpmProvider = rpmProvider,
                    revLimitProvider = revLimitProvider,
                    backfireProvider = backfireProvider,
                    modifier = Modifier.weight(1f),
                )
                Oscilloscope(
                    refreshProvider = rpmProvider,
                    waveformProvider = waveformProvider,
                    modifier = Modifier
                        .weight(1f)
                        .height(56.dp),
                )
            }

            // Left: gear controls | Right: throttle zone (matches right-hand motorcycle twistgrip)
            Row(
                modifier = Modifier
                    .fillMaxWidth()
                    .height(190.dp),
                horizontalArrangement = Arrangement.spacedBy(14.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                Column(
                    modifier = Modifier
                        .width(104.dp)
                        .fillMaxHeight(),
                    verticalArrangement = Arrangement.spacedBy(8.dp),
                    horizontalAlignment = Alignment.CenterHorizontally,
                ) {
                    ShiftButton(
                        symbol = "▲",
                        enabled = gear < EngineConfig.MAX_GEAR,
                        onClick = onShiftUp,
                        modifier = Modifier
                            .fillMaxWidth()
                            .weight(1f),
                    )
                    Column(horizontalAlignment = Alignment.CenterHorizontally) {
                        GearIndicator(gear = gear)
                        Text(
                            text = "GEAR ${if (gear == 0) "N" else gear}",
                            color = DashboardPalette.TextSecondary,
                            fontSize = 10.sp,
                            fontWeight = FontWeight.SemiBold,
                            letterSpacing = 1.sp,
                        )
                    }
                    ShiftButton(
                        symbol = "▼",
                        enabled = gear > EngineConfig.MIN_GEAR,
                        onClick = onShiftDown,
                        modifier = Modifier
                            .fillMaxWidth()
                            .weight(1f),
                    )
                }
                ThrottleZone(
                    throttleProvider = throttleProvider,
                    onThrottleChange = onThrottleChange,
                    modifier = Modifier
                        .weight(1f)
                        .fillMaxHeight(),
                )
            }
        }
    }
}

@Preview(showBackground = true, backgroundColor = 0xFF07090D, widthDp = 390, heightDp = 800)
@Composable
private fun DashboardScreenPreview() {
    val previewWaveform = FloatArray(512) { i -> (sin(i * 0.08f) * 0.7f).toFloat() }
    DashboardScreen(
        config = EngineConfig(),
        gear = 3,
        throttleProvider = { 0.45f },
        rpmProvider = { 6850f },
        revLimitProvider = { false },
        backfireProvider = { true },
        waveformProvider = { previewWaveform },
        onThrottleChange = {},
        onShiftUp = {},
        onShiftDown = {},
        onToggleIgnition = {},
        onOpenTuning = {},
    )
}
