package com.example.camapsfx2pebble.ui.components

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.layout.*
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Paint
import androidx.compose.ui.graphics.drawscope.drawIntoCanvas
import androidx.compose.ui.graphics.nativeCanvas
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.example.camapsfx2pebble.domain.GlucoseReading
import java.time.Instant
import java.time.ZoneId

@Composable
fun GlucoseHistoryChart(history: List<GlucoseReading>) {
    val now = Instant.now()
    val fourHoursAgo = now.minus(4, java.time.temporal.ChronoUnit.HOURS)
    val totalTimeMillis = 4 * 3_600_000f

    val chartData = history
        .filter { it.timestamp >= fourHoursAgo.toEpochMilli() }
        .sortedBy { it.timestamp }

    if (chartData.isEmpty()) {
        Text("Keine Daten", modifier = Modifier.padding(16.dp))
        return
    }

    val minYValue = 2.0
    val maxYValue = Math.floor(chartData.maxBy { it.glucose }.glucose.coerceAtLeast(15.0));
    val targetUpperBound = 10.0
    val targetLowerBound = 4.0
    val valueRange = maxYValue - minYValue

    val textColor = MaterialTheme.colorScheme.onSurface
    val targetColor = MaterialTheme.colorScheme.secondary

    Column(modifier = Modifier.fillMaxWidth()) {
        Text(
            text = "Verlauf",
            style = MaterialTheme.typography.titleMedium,
            modifier = Modifier.padding(bottom = 8.dp)
        )

        Canvas(modifier = Modifier
            .fillMaxWidth()
            .height(200.dp)) {
            val canvasWidth = size.width
            val canvasHeight = size.height
            val xAxisLabelsHeight = 15.dp.toPx()
            val graphHeight = canvasHeight - xAxisLabelsHeight

            val textPaint = Paint().asFrameworkPaint().apply {
                isAntiAlias = true
                textSize = 12.sp.toPx()
                color = textColor.hashCode()
            }

            val textPaintSmall = Paint().asFrameworkPaint().apply {
                isAntiAlias = true
                textSize = 8.sp.toPx()
                color = textColor.hashCode()
            }

            val hourPart = now.atZone(ZoneId.systemDefault()).minute / 60f

            for (i in 1..4) {
                val hour = (fourHoursAgo.atZone(ZoneId.systemDefault()).hour + i ) % 24
                val label = String.format("%02d:00", hour)
                val xPos =  (canvasWidth / 4f) * (-hourPart + i)
                val textWidth = textPaint.measureText(label)

                drawIntoCanvas {
                    it.nativeCanvas.drawText(
                        label,
                        (xPos- textWidth / 2).coerceIn(0f, canvasWidth - 30.dp.toPx()),
                        canvasHeight,
                        textPaint
                    )
                }
                drawLine(
                    color = Color.Gray,
                    start = Offset(xPos, 0f),
                    end = Offset(xPos, canvasHeight - xAxisLabelsHeight),
                    strokeWidth = 1.dp.toPx()
                )
            }


            val yValuesToLabel = listOf(minYValue, targetLowerBound, targetUpperBound, maxYValue)
            drawIntoCanvas {
                yValuesToLabel.forEach { value ->
                    it.nativeCanvas.drawText(
                        value.toString(),
                        0 - 5.dp.toPx(),
                        3.dp.toPx() + (graphHeight - (((value - minYValue) / valueRange) * graphHeight).toFloat()).coerceIn(
                            0f,
                            canvasHeight
                        ),
                        textPaintSmall
                    )
                }

            }


            drawRect(
                color = targetColor,
                Offset(
                    0f,
                    ((maxYValue - targetUpperBound)*(graphHeight/(maxYValue-minYValue))).toFloat()),
                Size(canvasWidth,((targetUpperBound -targetLowerBound)*(graphHeight/(maxYValue-minYValue))).toFloat()),
                alpha = 0.2f)

            chartData.forEach { reading ->
                val x = ((reading.timestamp - fourHoursAgo.toEpochMilli()) / totalTimeMillis) * canvasWidth
                val y = (graphHeight - (((reading.glucose - minYValue) / valueRange) * graphHeight).toFloat()).coerceIn(0f, graphHeight)

                val color : Color
                if (reading.glucose in targetLowerBound..targetUpperBound)
                    color = Color.Blue
                else if (reading.glucose == 0.0)
                    color = Color.Yellow
                else
                    color = Color.Red

                drawCircle(
                    color =  color,
                    radius = 2.dp.toPx(),
                    center = Offset(x, y)
                )
            }
        }
    }
}