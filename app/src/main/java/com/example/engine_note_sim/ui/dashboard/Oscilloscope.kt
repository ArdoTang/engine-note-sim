package com.example.engine_note_sim.ui.dashboard

import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.drawWithCache
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.tooling.preview.Preview
import androidx.compose.ui.unit.dp

@Composable
fun Oscilloscope(
    refreshProvider: () -> Float,
    waveformProvider: () -> FloatArray,
    modifier: Modifier = Modifier,
) {
    Spacer(
        modifier = modifier
            .clip(RoundedCornerShape(10.dp))
            .background(DashboardPalette.Panel)
            .drawWithCache {
                val path = Path()
                val strokeWidth = 1.5.dp.toPx()
                val stroke = Stroke(width = strokeWidth)
                val centerY = size.height * 0.5f
                val halfHeight = size.height * 0.46f
                val centerLineColor = DashboardPalette.PanelBorder
                val waveColor = DashboardPalette.Cyan
                val width = size.width
                onDrawBehind {
                    drawLine(
                        color = centerLineColor,
                        start = Offset(0f, centerY),
                        end = Offset(width, centerY),
                        strokeWidth = 1f,
                    )
                    // Subscribe to per-frame telemetry updates in the draw phase only.
                    refreshProvider()
                    val samples = waveformProvider()
                    if (width <= 0f || halfHeight <= 0f || samples.size < 2) return@onDrawBehind
                    path.reset()
                    val step = width / (samples.size - 1).toFloat()
                    var prevX = 0f
                    var prevY = centerY - samples[0].coerceIn(-1f, 1f) * halfHeight
                    path.moveTo(prevX, prevY)
                    for (i in 1 until samples.size) {
                        val x = i * step
                        val y = centerY - samples[i].coerceIn(-1f, 1f) * halfHeight
                        path.lineTo(x, y)
                        prevX = x
                        prevY = y
                    }
                    drawPath(path = path, color = waveColor, style = stroke)
                }
            },
    )
}

@Preview(widthDp = 200, heightDp = 56)
@Composable
private fun OscilloscopePreview() {
    val samples = FloatArray(512) { i -> kotlin.math.sin(i * 0.08f) * 0.7f }
    Oscilloscope(
        refreshProvider = { 0f },
        waveformProvider = { samples },
        modifier = Modifier
            .fillMaxSize()
            .padding(4.dp),
    )
}
