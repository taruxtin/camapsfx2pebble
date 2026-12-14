package com.example.camapsfx2pebble

import android.content.*
import android.os.Bundle
import android.os.PowerManager
import android.provider.Settings
import android.util.Log
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.compose.foundation.layout.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.core.content.ContextCompat
import androidx.core.net.toUri
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.LifecycleEventObserver
import com.example.camapsfx2pebble.domain.GlucoseRepository
import com.example.camapsfx2pebble.domain.GlucoseReading
import com.example.camapsfx2pebble.domain.WatchfaceColor
import com.example.camapsfx2pebble.domain.GraphPosition
import com.example.camapsfx2pebble.ui.ControlPanel
import com.example.camapsfx2pebble.ui.theme.CamAPSFX2PebbleTheme

class MainActivity : ComponentActivity() {
    private lateinit var repository: GlucoseRepository
    private val historyCache = mutableStateListOf<GlucoseReading>()
    private val numValues = mutableStateOf(0)
    private val lastReading = mutableStateOf(GlucoseReading(0, 0.0, false))
    private val backgroundColor = mutableStateOf(WatchfaceColor.BLACK)

    private fun setBackgroundColor(color: WatchfaceColor) {
        WatchfaceColor.save(this, color)
        backgroundColor.value = color
        WatchfaceColor.sendToPebble(this, color)
    }

    private val graphPosition = mutableStateOf(GraphPosition.BEHIND)

    private fun setGraphPosition(position: GraphPosition) {
        GraphPosition.save(this, position)
        graphPosition.value = position
        GraphPosition.sendToPebble(this, position)
    }



    private val receiver = object : BroadcastReceiver() {
        override fun onReceive(context: Context?, intent: Intent?) {
            intent?.let { nonNullIntent ->
                loadHistory()
            }
        }
    }

    fun loadHistory() {
        val historyList = repository.getHistory()
        numValues.value = historyList.size
        lastReading.value = historyList.lastOrNull() ?: GlucoseReading(0, 0.0, false)

        historyCache.clear()
        historyCache.addAll(historyList)
    }

    private fun fillWithTestData() {
        repository.fillWithTestData()
        loadHistory()
        Log.d("MainActivity", "Historie mit 50 Testdaten gefüllt.")
    }
//test

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge()

        repository = GlucoseRepository(this)

        // Receiver registrieren
        ContextCompat.registerReceiver(this, receiver, IntentFilter("com.example.camapsfx2pebble.NOTIFICATION_UPDATE"), ContextCompat.RECEIVER_NOT_EXPORTED)
        
        loadHistory()
        backgroundColor.value = WatchfaceColor.load(this)
        graphPosition.value = GraphPosition.load(this)



        setContent {
            var isNotificationListenerEnabled by remember { mutableStateOf(isNotificationListenerEnabled()) }
            var isBatteryOptimizationIgnored by remember { mutableStateOf(isBatteryOptimizationIgnored()) }

            DisposableEffect(lifecycle) {
                val observer = LifecycleEventObserver { _, event ->
                    if (event == Lifecycle.Event.ON_RESUME) {
                        isNotificationListenerEnabled = isNotificationListenerEnabled()
                        isBatteryOptimizationIgnored = isBatteryOptimizationIgnored()
                    }
                }
                lifecycle.addObserver(observer)
                onDispose {
                    lifecycle.removeObserver(observer)
                }
            }

            CamAPSFX2PebbleTheme {
                Scaffold(modifier = Modifier.fillMaxSize()) { innerPadding ->
                    ControlPanel(
                        modifier = Modifier.padding(innerPadding),
                        onOpenSettings = {
                            startActivity(Intent(Settings.ACTION_NOTIFICATION_LISTENER_SETTINGS))
                        },
                        onDisableBatteryOptimization = {
                            val intent = Intent(Settings.ACTION_REQUEST_IGNORE_BATTERY_OPTIMIZATIONS)
                            intent.data = "package:$packageName".toUri()
                            startActivity(intent)
                        },
                        onDeleteHistory = {
                            repository.clearHistory()
                            loadHistory()
                        },
                        onFillWithTestData = { fillWithTestData() },
                        backgroundColor = backgroundColor.value,
                        onBackgroundColorChange = { setBackgroundColor(it) },
                        graphPosition = graphPosition.value,
                        onGraphPositionChange = { setGraphPosition(it) },
                        isNotificationListenerEnabled = isNotificationListenerEnabled,
                        isBatteryOptimizationIgnored = isBatteryOptimizationIgnored,
                        numValues = numValues.value,
                        history = historyCache,
                        lastReading = lastReading.value
                    )
                }
            }
        }
    }

    override fun onDestroy() {
        super.onDestroy()
        unregisterReceiver(receiver)
    }

    private fun isNotificationListenerEnabled(): Boolean {
        val enabledListeners = Settings.Secure.getString(contentResolver, "enabled_notification_listeners")
        val myListener = ComponentName(this, BloodSugarListenerService::class.java).flattenToString()
        return enabledListeners?.contains(myListener) == true
    }

    private fun isBatteryOptimizationIgnored(): Boolean {
        val pm = getSystemService(Context.POWER_SERVICE) as PowerManager
        return pm.isIgnoringBatteryOptimizations(packageName)
    }
}