package com.example.camapsfx2pebble.domain

import android.content.Context
import android.os.Handler
import android.os.Looper
import androidx.core.content.edit
import com.getpebble.android.kit.PebbleKit
import com.getpebble.android.kit.util.PebbleDictionary
import java.util.UUID

/**
 * Position of the glucose graph on the watchface: behind the glucose value (large curve)
 * or below it (value never overlapped). [pebbleValue] is sent with the GRAPH_BELOW key.
 */
enum class GraphPosition(val label: String, val pebbleValue: Int) {
    BEHIND("Hinter der Zahl", 0),
    BELOW("Unter der Zahl", 1);

    companion object {
        private const val PREFS = "PebbleSettings"
        private const val KEY = "graphPosition"

        fun load(context: Context): GraphPosition {
            val name = context.getSharedPreferences(PREFS, Context.MODE_PRIVATE).getString(KEY, null)
            return entries.firstOrNull { it.name == name } ?: BEHIND
        }

        fun save(context: Context, position: GraphPosition) {
            context.getSharedPreferences(PREFS, Context.MODE_PRIVATE).edit { putString(KEY, position.name) }
        }

        private val WATCHFACE_UUID: UUID = UUID.fromString("4d585f01-9d00-42c9-99c1-2da8c0852005")
        private val RETRY_DELAYS_MS = longArrayOf(0, 2000, 5000, 15000)

        /**
         * Sends the position several times, like [WatchfaceColor.sendToPebble]: a single message is
         * dropped when the watch is busy. The watch ignores repeated equal values.
         */
        fun sendToPebble(context: Context, position: GraphPosition) {
            val appContext = context.applicationContext
            val handler = Handler(Looper.getMainLooper())
            RETRY_DELAYS_MS.forEach { delay ->
                handler.postDelayed({
                    val dict = PebbleDictionary()
                    dict.addInt32(PebbleAppMessageKeys.GRAPH_BELOW.ordinal, position.pebbleValue)
                    PebbleKit.sendDataToPebble(appContext, WATCHFACE_UUID, dict)
                }, delay)
            }
        }
    }
}
