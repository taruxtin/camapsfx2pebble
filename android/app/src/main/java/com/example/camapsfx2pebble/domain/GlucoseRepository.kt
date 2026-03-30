package com.example.camapsfx2pebble.domain

import android.content.Context
import android.content.SharedPreferences
import android.util.Log
import androidx.core.content.edit
import org.json.JSONArray
import org.json.JSONObject
import java.time.Instant
import kotlin.random.Random

class GlucoseRepository(context: Context) {
    private val prefs: SharedPreferences = context.getSharedPreferences("PebbleGlucoseData", Context.MODE_PRIVATE)
    private val HISTORY_KEY = "glucoseHistory"


    fun getHistory(): List<GlucoseReading> {
        val historyString = prefs.getString(HISTORY_KEY, "[]") ?: "[]"
        val historyList = mutableListOf<GlucoseReading>()
        try {
            val historyArray = JSONArray(historyString)
            for (i in 0 until historyArray.length()) {
                val o = historyArray.getJSONObject(i)
                historyList.add(
                    GlucoseReading(
                        timestamp = o.getLong("timestamp"),
                        glucose = o.getDouble("glucose"),
                        isAutoMode = o.getBoolean("autoMode")
                    )
                )
            }
        } catch (e: Exception) {
            Log.e("GlucoseRepository", "Could not parse glucoseHistory: $e")
        }
        return historyList
    }

    fun addReading(glucose: Double, autoMode: Boolean, timestamp: Long) {
        val historyList = getHistory().toMutableList()

        // Remove values older than 4 hours
        val cutoffTime = timestamp - (4 * 60 * 60 * 1000)
        historyList.removeAll { it.timestamp < cutoffTime }

        val newItem = GlucoseReading(timestamp, glucose, autoMode)
        historyList.add(newItem)

        val newHistoryArray = JSONArray()
        historyList.forEach {
            val itemJson = JSONObject().apply {
                put("timestamp", it.timestamp)
                put("glucose", it.glucose)
                put("autoMode", it.isAutoMode)
            }
            newHistoryArray.put(itemJson)
        }

        prefs.edit { putString(HISTORY_KEY, newHistoryArray.toString()) }
        Log.d("GlucoseRepository", "History updated. Value: $glucose, Entries: ${newHistoryArray.length()}")
    }

    fun clearHistory() {
        prefs.edit { putString(HISTORY_KEY, "[]") }
    }

    fun fillWithTestData() {
        val testDataArray = JSONArray()
        val now = Instant.now()

        // Create 50 test data points, ~5 mins apart, last ~4 hours
        for (i in 0 until 50) {
            val timestamp = now.minusSeconds((50 - i) * 5 * 60L).toEpochMilli()
            val glucoseValue = 8.0 + (Random.nextDouble() * 4.0) - 2.0

            val jsonObject = JSONObject().apply {
                put("timestamp", timestamp)
                put("glucose", glucoseValue)
                put("autoMode", true)
            }
            testDataArray.put(jsonObject)
        }

        prefs.edit {
            putString(HISTORY_KEY, testDataArray.toString())
        }
    }
}