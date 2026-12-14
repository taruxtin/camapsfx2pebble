package com.example.camapsfx2pebble

import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.os.BatteryManager
import android.os.Handler
import android.os.Looper
import android.service.notification.NotificationListenerService
import android.service.notification.StatusBarNotification
import android.util.Log
import android.view.View
import android.view.ViewGroup
import android.widget.RemoteViews
import android.widget.TextView
import android.widget.Toast
import com.example.camapsfx2pebble.domain.GlucoseReading
import com.example.camapsfx2pebble.domain.GlucoseRepository
import com.example.camapsfx2pebble.domain.PebbleAppMessageKeys
import com.example.camapsfx2pebble.domain.WatchfaceColor
import com.example.camapsfx2pebble.domain.GraphPosition
import com.example.camapsfx2pebble.domain.PebbleAppSnoozerMessageKeys
import com.example.camapsfx2pebble.domain.calculateTrend
import com.getpebble.android.kit.PebbleKit
import com.getpebble.android.kit.PebbleKit.PebbleDataReceiver
import com.getpebble.android.kit.util.PebbleDictionary
import java.util.UUID
import kotlin.math.roundToInt
import android.app.Notification


class BloodSugarListenerService : NotificationListenerService() {
    private lateinit var repository: GlucoseRepository
    private lateinit var lastGlucoseReading: GlucoseReading
    private var lastStravaDuration: Int = 0
    private var lastStravaDistance: Int = 0

    private var lastStravaSendingTime: Long = 0
    private var dataReceiver: PebbleDataReceiver? = null
    private var dataReceiverWatchApp: PebbleDataReceiver? = null
    private val PEBBLE_WATCHFACE_UUID = UUID.fromString("4d585f01-9d00-42c9-99c1-2da8c0852005")
    private val AUTO_MODE_ON_TEXTS = listOf("An", "Ein", "On")
    private val PEBBLE_WATCHAPP_UUID = UUID.fromString("aeace0f8-f26b-4eca-be66-c9ebcbe99890")

    override fun onCreate() {
        super.onCreate()
        repository = GlucoseRepository(this)
        lastGlucoseReading = repository.getHistory().lastOrNull() ?: GlucoseReading(0, 0.0, false)


        dataReceiver= object : PebbleDataReceiver(PEBBLE_WATCHFACE_UUID) {
            override fun receiveData(
                context: Context, transactionId: Int,
                dict: PebbleDictionary?
            ) {

                PebbleKit.sendAckToPebble(context, transactionId)
                val await = dict?.getInteger(PebbleAppMessageKeys.AWAIT_VALUES.ordinal)
                if (await != null && ::lastGlucoseReading.isInitialized && lastGlucoseReading.timestamp > (System.currentTimeMillis() - 300000)) {
                    sendLastGlucoseReadingToPebble()
                } else if (await != null) {
                    // No fresh value to send: send at least the watchface settings
                    WatchfaceColor.sendToPebble(context, WatchfaceColor.load(context))
                    GraphPosition.sendToPebble(context, GraphPosition.load(context))
                }
            }
        }
       registerReceiver(dataReceiver, IntentFilter("com.getpebble.action.app.RECEIVE"), Context.RECEIVER_EXPORTED)

        dataReceiverWatchApp = object : PebbleDataReceiver(PEBBLE_WATCHAPP_UUID) {
            override fun receiveData(
                context: Context, transactionId: Int,
                dict: PebbleDictionary?
            ) {
                PebbleKit.sendAckToPebble(context, transactionId)
                val await = dict?.getInteger(PebbleAppSnoozerMessageKeys.SNOOZE.ordinal)
                if (await != null) {
                    Toast.makeText(context, "Snooze aktiviert", Toast.LENGTH_SHORT).show()
                    Handler(Looper.getMainLooper()).postDelayed({
                        sendSnoozeToPebble()
                    }, 1000)

                }
            }
        }
        registerReceiver(dataReceiverWatchApp, IntentFilter("com.getpebble.action.app.RECEIVE"), Context.RECEIVER_EXPORTED)

    }


    override fun onDestroy() {
        super.onDestroy()
        if (dataReceiver != null) {
            unregisterReceiver(dataReceiver)
        }
        if (dataReceiverWatchApp != null) {
            unregisterReceiver(dataReceiverWatchApp)
        }
    }

    fun sendSnoozeToPebble() {
        val dict: PebbleDictionary  = PebbleDictionary()
        dict.addInt8(PebbleAppMessageKeys.SNOOZE.ordinal, 1)
        PebbleKit.sendDataToPebble(this, PEBBLE_WATCHFACE_UUID, dict)
    }

    fun sendLastGlucoseReadingToPebble() {
        val dict: PebbleDictionary  = PebbleDictionary()
        val history = repository.getHistory()
        val trend = calculateTrend(history)
        val graphData = calculateHistoryGraph(history)

        val batteryStatus: Intent? = IntentFilter(Intent.ACTION_BATTERY_CHANGED).let { ifilter ->
            this.registerReceiver(null, ifilter)
        }
        val batteryPct: Float? = batteryStatus?.let { intent ->
            val level: Int = intent.getIntExtra(BatteryManager.EXTRA_LEVEL, -1)
            val scale: Int = intent.getIntExtra(BatteryManager.EXTRA_SCALE, -1)
            level * 100 / scale.toFloat()
        }
        val batteryLevel = batteryPct?.toInt() ?: 0

        dict.addInt32(PebbleAppMessageKeys.GLUCOSE_VALUE.ordinal, (lastGlucoseReading.glucose*10).toInt())
        dict.addInt8(PebbleAppMessageKeys.AUTO_MODE_STATUS.ordinal, if (lastGlucoseReading.isAutoMode) 1 else 0)
        dict.addInt32(PebbleAppMessageKeys.TREND.ordinal, trend.ordinal)
        dict.addBytes(PebbleAppMessageKeys.HISTORY.ordinal, graphData)
        dict.addInt32(PebbleAppMessageKeys.PHONE_BATTERY.ordinal, batteryLevel)
        // Sent with every value, so the watchface gets the settings again after a reinstall
        dict.addInt32(PebbleAppMessageKeys.BACKGROUND_COLOR.ordinal, WatchfaceColor.load(this).pebbleArgb)
        dict.addInt32(PebbleAppMessageKeys.GRAPH_BELOW.ordinal, GraphPosition.load(this).pebbleValue)

        Log.e("PebbleBridge", "Sending glucose reading to Pebble: $lastGlucoseReading, trend: $trend, battery: $batteryLevel, graphSize: ${graphData.size}")

        PebbleKit.sendDataToPebble(this, PEBBLE_WATCHFACE_UUID, dict)
    }

    private fun calculateHistoryGraph(history: List<GlucoseReading>): ByteArray {
        val graphData = ByteArray(120)
        val endTime = System.currentTimeMillis()
        val sortedHistory = history.sortedBy { it.timestamp }.filter { it.glucose > 0.0 }

        for (i in 0 until 120) {
            // Calculate target time for this index (going backwards from now)
            // i=0 is oldest (now - 238 mins), i=119 is newest (now)
            // Or usually graph x=0 is left.
            val targetTime = endTime - (119 - i) * 2 * 60 * 1000

            // Find reading closest to targetTime
            // We look for readings around targetTime to interpolate or pick nearest
            // Since readings are typically every 5 mins, and we sample every 2 mins, interpolation is best.

            val nextIndex = sortedHistory.indexOfFirst { it.timestamp >= targetTime }
            var value: Double? = null

            if (nextIndex != -1) {
                val next = sortedHistory[nextIndex]
                val prev = if (nextIndex > 0) sortedHistory[nextIndex - 1] else null

                if (prev != null) {
                    // Interpolate between prev and next
                    val timeDiff = next.timestamp - prev.timestamp
                    if (timeDiff <= 15 * 60 * 1000) { // Only interpolate if gap <= 15 mins
                        val factor = (targetTime - prev.timestamp).toDouble() / timeDiff
                        // Linear interpolation
                        value = prev.glucose + factor * (next.glucose - prev.glucose)
                    }
                } else {
                    // No previous reading, check if next is close enough
                    if (next.timestamp - targetTime <= 10 * 60 * 1000) {
                        value = next.glucose
                    }
                }
            } else {
                // All readings are before targetTime
                val last = sortedHistory.lastOrNull()
                if (last != null && targetTime - last.timestamp <= 10 * 60 * 1000) {
                    value = last.glucose
                }
            }

            if (value != null) {
                // Scale by 10 and clamp to byte range (0-255)
                // 255 represents 25.5 mmol/L
                val scaled = (value * 10).roundToInt()
                graphData[i] = scaled.coerceIn(0, 255).toByte()
            } else {
                graphData[i] = 0
            }
        }
        return graphData
    }

    fun parseGlucoseNotification(sbn: StatusBarNotification) {
        val notification = sbn.notification
        val extractedTexts = mutableListOf<String>()

        listOfNotNull(
            notification.contentView,
            notification.bigContentView,
            notification.headsUpContentView
        ).forEach { view ->
            extractTextByInflating(sbn.packageName, view, extractedTexts)
        }

        var glucoseValue: Double? = null
        var autoModeStatus: Boolean? = null

        val distinctTexts = extractedTexts.distinct()

        // Nach Blutzuckerwert, Einheit und Auto mode suchen
        for (i in distinctTexts.indices) {
            val text = distinctTexts[i].trim()
            if (text.matches(Regex("^\\d+([.,]\\d+)?$"))) {
                // Nur den ersten plausiblen Wert nehmen (mmol/L), andere Zahlen im Layout ignorieren
                val value = text.replace(",", ".").toDoubleOrNull()
                if (glucoseValue == null && value != null && value > 0.0 && value < 40.0) {
                    glucoseValue = value
                }
            } else if (text.equals("Auto mode", ignoreCase = true) && i + 1 < distinctTexts.size) {
                // Der Status (z.B. "An" oder "Aus") steht im Layout direkt nach "Auto mode"
                val status = distinctTexts[i + 1].trim()
                autoModeStatus = AUTO_MODE_ON_TEXTS.any { status.equals(it, ignoreCase = true) }
            } else if (text.equals("---", ignoreCase = true)) {
                glucoseValue = 0.0
            }
        }

        val currentTime = System.currentTimeMillis()

        if (glucoseValue != null && autoModeStatus != null) {
            // Nur speichern, wenn sich der Wert geändert hat oder 1 Minute vergangen sind
            if (!::lastGlucoseReading.isInitialized || lastGlucoseReading.glucose != glucoseValue || (currentTime - lastGlucoseReading.timestamp) >  60 * 1000) {
                repository.addReading(glucoseValue, autoModeStatus, currentTime)



                lastGlucoseReading = GlucoseReading(currentTime, glucoseValue, autoModeStatus)
                sendLastGlucoseReadingToPebble()

                val intent = Intent("com.example.camapsfx2pebble.NOTIFICATION_UPDATE")
                intent.setPackage(packageName)
                intent.putExtra("glucose", glucoseValue)
                intent.putExtra("autoModeStatus", autoModeStatus)
                intent.putExtra("timestamp", currentTime)

                sendBroadcast(intent)
            }
        }
    }

    fun parseStravaNotification(sbn: StatusBarNotification) {
        val extras = sbn.notification?.extras ?: return
        val title = extras.getCharSequence(Notification.EXTRA_TITLE)?.toString() ?: return

        try {
            val parts = title.split("·").map { it.trim() }
            if (parts.size < 3) return

            val durationStr = parts[1]
            val distanceStr = parts[2]

            // Abbruch, wenn es keine Workout-Benachrichtigung ist
            if (!durationStr.contains(":")) return

            // Zeit parsen
            val timeParts = durationStr.split(":").mapNotNull { it.toIntOrNull() }
            val durationSeconds: Int = when (timeParts.size) {
                2 -> timeParts[0] * 60 + timeParts[1]
                3 -> timeParts[0] * 3600 + timeParts[1] * 60 + timeParts[2]
                else -> return // Abbruch bei unerwartetem Format
            }

            // Distanz parsen
            val distanceClean = distanceStr.replace(Regex("[^0-9.,]"), "").replace(",", ".")
            val distanceDouble = distanceClean.toDoubleOrNull() ?: return // Abbruch bei Parse-Fehler
            val distanceMeters = (distanceDouble * 1000).toInt()


            val dict = PebbleDictionary()

            // Sende immer in den ersten 10 Sekunden, um lastStavaDuration und lastStravaDistance zu resetten bei neuer Aufzeichnung
            if(durationSeconds < 10 || this.lastStravaSendingTime < System.currentTimeMillis() - 10000) { // Sende neue Zeit nur alle 10 Sekunden (Akkusparen)
                dict.addInt32(PebbleAppMessageKeys.FITNESS_SECONDS.ordinal, durationSeconds)
                this.lastStravaDuration = durationSeconds
                this.lastStravaSendingTime = System.currentTimeMillis()
            }
            if(durationSeconds < 10 || distanceMeters > this.lastStravaDistance) { // Sende Distanz nur, wenn wirklich grösser
                dict.addInt32(PebbleAppMessageKeys.FITNESS_METERS.ordinal, distanceMeters)
                this.lastStravaDistance = distanceMeters
            }
            if(dict.size() > 0)
                PebbleKit.sendDataToPebble(this, PEBBLE_WATCHFACE_UUID, dict)

        } catch (e: Exception) {
            Log.e("PebbleBridge", "Fehler beim Parsen der Strava-Benachrichtigung", e)
        }
    }


    override fun onNotificationPosted(sbn: StatusBarNotification) {
        if (sbn.packageName == "com.camdiab.fx_alert.mmoll") {
            parseGlucoseNotification(sbn)
        } else if( sbn.packageName == "com.strava") {
            parseStravaNotification(sbn)
        }
    }

    /**
     * Erstellt den Kontext der fremden App, baut das Layout im Speicher auf
     * und durchsucht es nach TextViews.
     */
    private fun extractTextByInflating(packageName: String, remoteViews: RemoteViews?, outList: MutableList<String>) {
        if (remoteViews == null) return

        try {
            val remoteContext = applicationContext.createPackageContext(packageName, Context.CONTEXT_RESTRICTED)
            val view = remoteViews.apply(remoteContext, null)
            traverseViewHierarchy(view, outList)
        } catch (e: Exception) {
            Log.e("PebbleBridge", "Fehler beim Inflaten von $packageName: ${e.message}")
        }
    }

    /**
     * Rekursive Suche nach allen TextViews im Layout.
     */
    private fun traverseViewHierarchy(view: View?, outList: MutableList<String>) {
        if (view is TextView) {
            val text = view.text?.toString()
            if (!text.isNullOrBlank()) {
                outList.add(text)
            }
        }
        if (view is ViewGroup) {
            for (i in 0 until view.childCount) {
                traverseViewHierarchy(view.getChildAt(i), outList)
            }
        }
    }
}