package com.example.engine_note_sim.ui.dashboard

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.gestures.awaitEachGesture
import androidx.compose.foundation.gestures.awaitFirstDown
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.runtime.withFrameNanos
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.tooling.preview.Preview
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import kotlinx.coroutines.Job
import kotlinx.coroutines.launch
import kotlin.math.exp

private val ThrottleShape = RoundedCornerShape(14.dp)

// Return-spring time constant (~48 ms) gives a fast, smooth release (~180 ms to 0%).
private const val THROTTLE_RELEASE_TAU_SEC = 0.048f

@Composable
fun ThrottleZone(
    throttleProvider: () -> Float,
    onThrottleChange: (Float) -> Unit,
    modifier: Modifier = Modifier,
) {
    val callbackState = rememberUpdatedState(onThrottleChange)
    val throttleState = rememberUpdatedState(throttleProvider)
    val scope = rememberCoroutineScope()
    var releaseJob by remember { mutableStateOf<Job?>(null) }
    val shape = ThrottleShape

    Box(
        modifier = modifier
            .clip(shape)
            .background(DashboardPalette.Panel)
            .drawBehind {
                if (size.height <= 0f || size.width <= 0f) return@drawBehind
                val throttle = throttleState.value().coerceIn(0f, 1f)
                if (throttle > 0f) {
                    val fillHeight = size.height * throttle
                    val top = size.height - fillHeight
                    drawRect(
                        brush = Brush.verticalGradient(
                            colors = listOf(
                                DashboardPalette.Accent.copy(alpha = 0.55f),
                                DashboardPalette.Accent.copy(alpha = 0.12f),
                            ),
                            startY = top,
                            endY = size.height,
                        ),
                        topLeft = Offset(0f, top),
                        size = Size(size.width, fillHeight),
                    )
                }
                for (i in 1..9) {
                    val y = size.height * i / 10f
                    drawLine(
                        color = DashboardPalette.PanelBorder.copy(alpha = 0.8f),
                        start = Offset(10.dp.toPx(), y),
                        end = Offset(size.width - 10.dp.toPx(), y),
                        strokeWidth = 1f,
                    )
                }
            }
            .border(1.dp, DashboardPalette.PanelBorder, shape)
            .pointerInput(Unit) {
                awaitEachGesture {
                    val down = awaitFirstDown(requireUnconsumed = false)
                    down.consume()
                    releaseJob?.cancel()
                    releaseJob = null

                    val height = size.height.coerceAtLeast(1)
                    var lastValue = (1f - down.position.y / height).coerceIn(0f, 1f)
                    callbackState.value(lastValue)

                    try {
                        while (true) {
                            val event = awaitPointerEvent()
                            val pressedChanges = event.changes.filter { it.pressed }
                            if (pressedChanges.isEmpty()) break
                            val active = pressedChanges.last()
                            active.consume()
                            lastValue = (1f - active.position.y / height).coerceIn(0f, 1f)
                            callbackState.value(lastValue)
                        }
                    } finally {
                        val startValue = lastValue.coerceIn(0f, 1f)
                        if (startValue > 0.005f) {
                            releaseJob = scope.launch {
                                var current = startValue
                                var lastFrameNanos = withFrameNanos { it }
                                while (current > 0.005f) {
                                    val nowNanos = withFrameNanos { it }
                                    val dt = ((nowNanos - lastFrameNanos) / 1_000_000_000f)
                                        .coerceIn(0f, 0.05f)
                                    lastFrameNanos = nowNanos
                                    current *= exp(-dt / THROTTLE_RELEASE_TAU_SEC)
                                    if (current <= 0.005f) {
                                        current = 0f
                                    }
                                    callbackState.value(current)
                                }
                            }
                        } else {
                            callbackState.value(0f)
                        }
                    }
                }
            },
    ) {
        Text(
            text = "THROTTLE",
            color = DashboardPalette.TextSecondary,
            fontSize = 12.sp,
            fontWeight = FontWeight.Bold,
            letterSpacing = 1.5.sp,
            modifier = Modifier
                .align(Alignment.TopCenter)
                .padding(top = 10.dp),
        )
    }
}

@Preview(showBackground = true, backgroundColor = 0xFF07090D, widthDp = 320, heightDp = 220)
@Composable
private fun ThrottleZonePreview() {
    ThrottleZone(
        throttleProvider = { 0.6f },
        onThrottleChange = {},
        modifier = Modifier
            .padding(12.dp)
            .size(width = 260.dp, height = 190.dp),
    )
}
