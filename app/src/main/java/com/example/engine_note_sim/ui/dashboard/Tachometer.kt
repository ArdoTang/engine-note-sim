package com.example.engine_note_sim.ui.dashboard

import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.drawWithCache
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.text.TextLayoutResult
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.drawText
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.rememberTextMeasurer
import androidx.compose.ui.tooling.preview.Preview
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import kotlin.math.ceil
import kotlin.math.cos
import kotlin.math.min
import kotlin.math.sin

private const val TACH_START_ANGLE = 135f
private const val TACH_SWEEP_ANGLE = 270f

// Give generous room past redline so downshift mechanical over-rev is clearly visible on the dial.
private fun dynamicMaxRpm(redlineRpm: Float): Float {
    val raw = redlineRpm * 1.18f
    val step = 2000f
    return (ceil(raw / step) * step).coerceIn(8000f, 24000f)
}

@Composable
fun Tachometer(
    rpmProvider: () -> Float,
    redlineRpm: Float,
    modifier: Modifier = Modifier,
    maxRpm: Float = dynamicMaxRpm(redlineRpm),
) {
    val textMeasurer = rememberTextMeasurer()
    Spacer(
        modifier = modifier.drawWithCache {
            val safeMaxRpm = maxRpm.coerceAtLeast(1f)
            val width = size.width
            val height = size.height
            val valid = width > 0f && height > 0f
            val center = Offset(width / 2f, height / 2f)
            val radius = min(width, height) * 0.43f
            val ringStroke = 10.dp.toPx()
            val arcTopLeft = Offset(center.x - radius, center.y - radius)
            val arcSize = Size(radius * 2f, radius * 2f)
            val tickOuter = radius - ringStroke / 2f - 2.dp.toPx()
            val majorLen = 14.dp.toPx()
            val minorLen = 7.dp.toPx()
            val labelRadius = tickOuter - majorLen - 12.dp.toPx()
            val needleLength = tickOuter - 2.dp.toPx()

            fun angleFor(rpm: Float): Float = TACH_START_ANGLE + (rpm / safeMaxRpm) * TACH_SWEEP_ANGLE
            fun direction(angleDeg: Float): Offset {
                val rad = Math.toRadians(angleDeg.toDouble())
                return Offset(cos(rad).toFloat(), sin(rad).toFloat())
            }

            // Use 2000 RPM major ticks above 12k so labels remain clean and legible.
            val majorStep = if (safeMaxRpm > 12000f) 2000f else 1000f
            val minorStep = majorStep / 2f

            val majorTicks = Path()
            val minorTicks = Path()
            var tickRpm = 0f
            while (tickRpm <= safeMaxRpm + 0.5f) {
                val isMajor = ((tickRpm % majorStep) < 0.5f) || ((majorStep - (tickRpm % majorStep)) < 0.5f)
                val dir = direction(angleFor(tickRpm))
                val length = if (isMajor) majorLen else minorLen
                val start = center + dir * tickOuter
                val end = center + dir * (tickOuter - length)
                (if (isMajor) majorTicks else minorTicks).apply {
                    moveTo(start.x, start.y)
                    lineTo(end.x, end.y)
                }
                tickRpm += minorStep
            }

            val labelStyle = TextStyle(
                color = DashboardPalette.TextSecondary,
                fontSize = 11.sp,
                fontWeight = FontWeight.Medium,
            )
            val labels = ArrayList<Pair<TextLayoutResult, Offset>>()
            var labelRpm = 0f
            while (labelRpm <= safeMaxRpm + 0.5f) {
                val layout = textMeasurer.measure(
                    text = (labelRpm / 1000f).toInt().toString(),
                    style = labelStyle,
                )
                val pos = center + direction(angleFor(labelRpm)) * labelRadius
                val topLeft = Offset(pos.x - layout.size.width / 2f, pos.y - layout.size.height / 2f)
                labels += layout to topLeft
                labelRpm += majorStep
            }

            val captionLayout = textMeasurer.measure(
                text = "RPM x1000",
                style = TextStyle(
                    color = DashboardPalette.TextSecondary.copy(alpha = 0.7f),
                    fontSize = 10.sp,
                    fontWeight = FontWeight.Medium,
                ),
            )
            val captionTopLeft = Offset(
                center.x - captionLayout.size.width / 2f,
                center.y + radius * 0.42f,
            )

            val redlineFraction = (redlineRpm / safeMaxRpm).coerceIn(0f, 1f)
            val redlineAngle = TACH_START_ANGLE + redlineFraction * TACH_SWEEP_ANGLE
            val trackStroke = Stroke(width = ringStroke, cap = StrokeCap.Round)
            val glowStroke = Stroke(width = ringStroke * 2.4f, cap = StrokeCap.Round)
            val progressBrush = Brush.sweepGradient(
                0f to DashboardPalette.ShiftRed,
                0.125f to DashboardPalette.ShiftRed,
                0.375f to DashboardPalette.Cyan,
                0.75f to DashboardPalette.Accent,
                1f to DashboardPalette.ShiftRed,
                center = center,
            )
            val needleStroke = 4.dp.toPx()
            val hubRadius = 9.dp.toPx()
            val tailLength = radius * 0.14f
            val majorTickColor = DashboardPalette.TextSecondary
            val minorTickColor = DashboardPalette.PanelBorder
            val trackColor = DashboardPalette.PanelBorder
            val redlineColor = DashboardPalette.ShiftRed
            val needleColor = DashboardPalette.Needle

            onDrawBehind {
                if (!valid) return@onDrawBehind

                drawArc(
                    color = trackColor,
                    startAngle = TACH_START_ANGLE,
                    sweepAngle = TACH_SWEEP_ANGLE,
                    useCenter = false,
                    topLeft = arcTopLeft,
                    size = arcSize,
                    style = trackStroke,
                )
                if (redlineFraction < 1f) {
                    drawArc(
                        color = redlineColor,
                        startAngle = redlineAngle,
                        sweepAngle = (1f - redlineFraction) * TACH_SWEEP_ANGLE,
                        useCenter = false,
                        topLeft = arcTopLeft,
                        size = arcSize,
                        style = trackStroke,
                    )
                }

                drawPath(path = minorTicks, color = minorTickColor, style = Stroke(width = 1.5.dp.toPx()))
                drawPath(path = majorTicks, color = majorTickColor, style = Stroke(width = 2.dp.toPx()))
                labels.forEach { (layout, offset) -> drawText(layout, topLeft = offset) }
                drawText(captionLayout, topLeft = captionTopLeft)

                // Dynamic layer: read high-frequency RPM only in the draw phase.
                val rpm = rpmProvider()
                val fraction = (rpm / safeMaxRpm).coerceIn(0f, 1f)
                val sweep = fraction * TACH_SWEEP_ANGLE

                drawArc(
                    color = DashboardPalette.Accent.copy(alpha = 0.16f),
                    startAngle = TACH_START_ANGLE,
                    sweepAngle = sweep,
                    useCenter = false,
                    topLeft = arcTopLeft,
                    size = arcSize,
                    style = glowStroke,
                )
                drawArc(
                    brush = progressBrush,
                    startAngle = TACH_START_ANGLE,
                    sweepAngle = sweep,
                    useCenter = false,
                    topLeft = arcTopLeft,
                    size = arcSize,
                    style = trackStroke,
                )

                val needleDir = direction(TACH_START_ANGLE + sweep)
                val tip = center + needleDir * needleLength
                val tail = center - needleDir * tailLength
                drawLine(
                    color = needleColor,
                    start = tail,
                    end = tip,
                    strokeWidth = needleStroke,
                    cap = StrokeCap.Round,
                )
                drawCircle(color = needleColor, radius = hubRadius, center = center)
                drawCircle(color = DashboardPalette.Panel, radius = hubRadius * 0.45f, center = center)
            }
        },
    )
}

@Preview(showBackground = true, backgroundColor = 0xFF07090D, widthDp = 320, heightDp = 320)
@Composable
private fun TachometerPreview() {
    Tachometer(
        rpmProvider = { 16850f },
        redlineRpm = 14500f,
        modifier = Modifier
            .fillMaxSize()
            .padding(8.dp),
    )
}
