package com.example.engine_note_sim.ui.dashboard

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.tooling.preview.Preview
import androidx.compose.ui.unit.dp

private const val SHIFT_LIGHT_COUNT = 7
private const val SHIFT_LIGHT_BASE_THRESHOLD = 0.70f
private const val SHIFT_LIGHT_STEP = 0.045f

@Composable
fun ShiftLights(
    rpmProvider: () -> Float,
    redlineRpm: Float,
    modifier: Modifier = Modifier,
) {
    Canvas(
        modifier = modifier
            .fillMaxWidth()
            .height(18.dp)
            .clip(RoundedCornerShape(9.dp))
            .background(DashboardPalette.Panel)
            .padding(horizontal = 10.dp, vertical = 4.dp),
    ) {
        if (size.width <= 0f || size.height <= 0f) return@Canvas
        val rpm = rpmProvider()
        val fraction = (rpm / redlineRpm.coerceAtLeast(1f)).coerceIn(0f, 1.2f)
        val radius = (size.height * 0.5f).coerceAtLeast(1f)
        val spacing = (size.width - radius * 2f) / (SHIFT_LIGHT_COUNT - 1).coerceAtLeast(1)
        val centerY = size.height * 0.5f

        for (index in 0 until SHIFT_LIGHT_COUNT) {
            val threshold = SHIFT_LIGHT_BASE_THRESHOLD + index * SHIFT_LIGHT_STEP
            val lit = fraction >= threshold
            val color = when {
                index <= 2 -> DashboardPalette.ShiftGreen
                index <= 4 -> DashboardPalette.ShiftAmber
                else -> DashboardPalette.ShiftRed
            }
            val center = Offset(radius + spacing * index, centerY)
            if (lit) {
                drawCircle(color = color.copy(alpha = 0.22f), radius = radius * 1.9f, center = center)
                drawCircle(color = color, radius = radius * 0.9f, center = center)
            } else {
                drawCircle(color = color.copy(alpha = 0.12f), radius = radius * 0.9f, center = center)
            }
        }
    }
}

@Preview(widthDp = 320)
@Composable
private fun ShiftLightsPreview() {
    ShiftLights(rpmProvider = { 6200f }, redlineRpm = 8000f)
}
