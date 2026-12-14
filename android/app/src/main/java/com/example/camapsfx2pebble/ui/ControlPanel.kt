package com.example.camapsfx2pebble.ui

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.material3.*
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.unit.dp
import com.example.camapsfx2pebble.domain.GlucoseReading
import com.example.camapsfx2pebble.domain.WatchfaceColor
import com.example.camapsfx2pebble.domain.GraphPosition
import com.example.camapsfx2pebble.ui.components.GlucoseHeader
import com.example.camapsfx2pebble.ui.components.GlucoseHistoryChart
import com.example.camapsfx2pebble.ui.components.PermissionRow

@Composable
fun ControlPanel(
    modifier: Modifier = Modifier,
    onOpenSettings: () -> Unit,
    onDisableBatteryOptimization: () -> Unit,
    onDeleteHistory: () -> Unit,
    onFillWithTestData: () -> Unit,
    backgroundColor: WatchfaceColor,
    onBackgroundColorChange: (WatchfaceColor) -> Unit,
    graphPosition: GraphPosition,
    onGraphPositionChange: (GraphPosition) -> Unit,
    isNotificationListenerEnabled: Boolean,
    isBatteryOptimizationIgnored: Boolean,
    numValues: Int,
    history: List<GlucoseReading>,
    lastReading: GlucoseReading
) {
    LazyColumn(
        modifier = modifier
            .fillMaxSize()
            .padding(16.dp),
        horizontalAlignment = Alignment.CenterHorizontally,
        verticalArrangement = Arrangement.spacedBy(16.dp)
    ) {
        item {

            Text(text = "CamAPS FX Bridge", style = MaterialTheme.typography.headlineMedium)
            Spacer(modifier = Modifier.height(8.dp))
        }

        item {
            Card(
                modifier = Modifier.fillMaxWidth(),
                elevation = CardDefaults.cardElevation(defaultElevation = 4.dp)
            ) {
                Column(modifier = Modifier.padding(16.dp)) {
                    Text(
                        text = "Aktueller Wert",
                        style = MaterialTheme.typography.titleLarge,
                        modifier = Modifier.padding(bottom = 8.dp)
                    )
                    GlucoseHeader(history = history, lastReading)
                }
            }
        }

        item {
            Card(
                modifier = Modifier.fillMaxWidth(),
                elevation = CardDefaults.cardElevation(defaultElevation = 4.dp)
            ) {
                Column(modifier = Modifier.padding(16.dp)) {
                    GlucoseHistoryChart(history = history)
                }
            }
        }

        item {
            Card(
                modifier = Modifier.fillMaxWidth(),
                elevation = CardDefaults.cardElevation(defaultElevation = 4.dp)
            ) {
                Column(modifier = Modifier.padding(16.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    Text(text = "Systemstatus", style = MaterialTheme.typography.titleLarge)
                    PermissionRow(
                        text = "Benachrichtigungszugriff",
                        isGranted = isNotificationListenerEnabled,
                        onClick = onOpenSettings
                    )
                    PermissionRow(
                        text = "Akku-Optimierung",
                        isGranted = isBatteryOptimizationIgnored,
                        onClick = onDisableBatteryOptimization
                    )
                }
            }
        }

        item {
            Card(
                modifier = Modifier.fillMaxWidth(),
                elevation = CardDefaults.cardElevation(defaultElevation = 4.dp)
            ) {
                Column(modifier = Modifier.padding(16.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    Text(text = "Watchface", style = MaterialTheme.typography.titleLarge)
                    Text(
                        text = "Hintergrund der unteren Hälfte, passend zum Armband",
                        style = MaterialTheme.typography.bodyMedium
                    )
                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        horizontalArrangement = Arrangement.spacedBy(8.dp)
                    ) {
                        WatchfaceColor.entries.forEach { color ->
                            FilterChip(
                                selected = color == backgroundColor,
                                onClick = { onBackgroundColorChange(color) },
                                label = { Text(color.label) },
                                leadingIcon = {
                                    Box(
                                        modifier = Modifier
                                            .size(16.dp)
                                            .clip(CircleShape)
                                            .background(Color(color.previewArgb))
                                            .border(BorderStroke(1.dp, Color.Gray), CircleShape)
                                    )
                                }
                            )
                        }
                    }
                    Text(text = "Verlauf", style = MaterialTheme.typography.titleMedium)
                    Text(
                        text = "Hinter der Zahl: grössere Kurve. Unter der Zahl: Wert nie verdeckt.",
                        style = MaterialTheme.typography.bodyMedium
                    )
                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        horizontalArrangement = Arrangement.spacedBy(8.dp)
                    ) {
                        GraphPosition.entries.forEach { position ->
                            FilterChip(
                                selected = position == graphPosition,
                                onClick = { onGraphPositionChange(position) },
                                label = { Text(position.label) }
                            )
                        }
                    }
                }
            }
        }

        item {
            Card(
                modifier = Modifier.fillMaxWidth(),
                elevation = CardDefaults.cardElevation(defaultElevation = 4.dp)
            ) {
                Column(modifier = Modifier.padding(16.dp)) {
                    Text(text = "Debugging", style = MaterialTheme.typography.titleLarge)
                    Text(
                        text = "Anzahl Werte im Speicher: $numValues",
                        style = MaterialTheme.typography.bodyMedium,
                        modifier = Modifier.padding(bottom = 8.dp)
                    )
                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        horizontalArrangement = Arrangement.spacedBy(8.dp)
                    ) {
                        Button(onClick = onFillWithTestData, modifier = Modifier.weight(1f)) {
                            Text("Testdaten laden", style = MaterialTheme.typography.bodySmall)
                        }
                        Button(onClick = onDeleteHistory, modifier = Modifier.weight(1f)) {
                            Text("Historie löschen", style = MaterialTheme.typography.bodySmall)
                        }
                    }
                }
            }
        }
    }
}