package com.example.camapsfx2pebble.ui.components

import androidx.compose.foundation.layout.*
import androidx.compose.foundation.background
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.example.camapsfx2pebble.domain.GlucoseReading
import com.example.camapsfx2pebble.domain.GlucoseTrend
import com.example.camapsfx2pebble.domain.calculateTrend
import java.lang.System
import java.time.Instant
import java.time.ZoneId
import java.time.format.DateTimeFormatter

@Composable
fun GlucoseHeader(
    history: List<GlucoseReading>,
    lastReading: GlucoseReading
) {
    val currentTrend = calculateTrend(history)

    val lastValue = lastReading.glucose
    val timeFormatter = remember { DateTimeFormatter.ofPattern("HH:mm:ss") }
    val now = System.currentTimeMillis()

    Row(
        verticalAlignment = Alignment.CenterVertically,
        modifier = Modifier.fillMaxWidth(),
        horizontalArrangement = Arrangement.SpaceBetween
    ) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Text(
                text = if (lastValue > 0) "%.1f".format(lastValue) else "--.-",
                style = MaterialTheme.typography.displayMedium
            )
            Text(
                text = currentTrend.symbol,
                style = MaterialTheme.typography.displaySmall,
                modifier = Modifier.padding(start = 8.dp),
                color = if (currentTrend == GlucoseTrend.NONE) Color.Gray else Color.Unspecified
            )
            Spacer(modifier = Modifier.width(12.dp))

            // Auto Mode Indicator
            Box(
                modifier = Modifier
                    .background(
                        color = if (lastReading.isAutoMode) MaterialTheme.colorScheme.primaryContainer else Color.LightGray,
                        shape = RoundedCornerShape(4.dp)
                    )
                    .padding(horizontal = 6.dp, vertical = 2.dp)
            ) {
                Text(
                    text = if (lastReading.isAutoMode) "Auto" else "Manuell",
                    style = MaterialTheme.typography.labelSmall,
                    color = if (lastReading.isAutoMode) MaterialTheme.colorScheme.onPrimaryContainer else Color.Black,
                    fontWeight = FontWeight.Bold
                )
            }
        }

        if (lastReading.timestamp > 0) {
            val formattedTime = remember(lastReading.timestamp) {
                Instant.ofEpochMilli(lastReading.timestamp)
                    .atZone(ZoneId.systemDefault())
                    .toLocalTime()
                    .format(timeFormatter)
            }

            Column(horizontalAlignment = Alignment.End) {
                Text(
                    text = "um $formattedTime",
                    style = MaterialTheme.typography.bodyMedium,
                    color = if ((now - lastReading.timestamp) > 5 * 60 * 1000L) Color.Red else Color.Gray
                )
                
                val diffMillis = now - lastReading.timestamp
                val diffSeconds = diffMillis / 1000
                val diffMinutes = diffSeconds / 60
                
                val agoText = if (diffMinutes < 1) {
                    "vor ${diffSeconds}s"
                } else {
                    "vor ${diffMinutes}m"
                }
                
                Text(
                    text = agoText,
                    style = MaterialTheme.typography.labelSmall,
                    color = Color.Gray
                )
            }
        }
    }
}