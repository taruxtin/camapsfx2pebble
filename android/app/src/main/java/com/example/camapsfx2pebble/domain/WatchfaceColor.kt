package com.example.camapsfx2pebble.domain

import android.content.Context
import android.os.Handler
import android.os.Looper
import androidx.core.content.edit
import com.getpebble.android.kit.PebbleKit
import com.getpebble.android.kit.util.PebbleDictionary
import java.util.UUID

/**
 * Background color of the lower watchface half, to match the watch strap.
 * [pebbleArgb] is the Pebble GColor8 value (0b11RRGGBB), [previewArgb] the same color for the app UI.
 */
enum class WatchfaceColor(val label: String, val pebbleArgb: Int, val previewArgb: Long) {
    BLACK("Schwarz", 0xC0, 0xFF000000),
    WHITE("Weiss", 0xFF, 0xFFFFFFFF),
    BLUE("Blau", 0xDB, 0xFF55AAFF); // GColorPictonBlue, matches the light blue strap

    companion object {
        private const val PREFS = "PebbleSettings"
        private const val KEY = "backgroundColor"

        fun load(context: Context): WatchfaceColor {
            val name = context.getSharedPreferences(PREFS, Context.MODE_PRIVATE).getString(KEY, null)
            return entries.firstOrNull { it.name == name } ?: BLACK
        }

        private val WATCHFACE_UUID: UUID = UUID.fromString("4d585f01-9d00-42c9-99c1-2da8c0852005")
        private val RETRY_DELAYS_MS = longArrayOf(0, 2000, 5000, 15000)

        /**
         * Sends the color to the watchface several times: a single message is dropped when the
         * watch is busy (e.g. receiving a glucose value). The watch ignores repeated equal colors.
         */
        fun sendToPebble(context: Context, color: WatchfaceColor) {
            val appContext = context.applicationContext
            val handler = Handler(Looper.getMainLooper())
            RETRY_DELAYS_MS.forEach { delay ->
                handler.postDelayed({
                    val dict = PebbleDictionary()
                    dict.addInt32(PebbleAppMessageKeys.BACKGROUND_COLOR.ordinal, color.pebbleArgb)
                    PebbleKit.sendDataToPebble(appContext, WATCHFACE_UUID, dict)
                }, delay)
            }
        }

        fun save(context: Context, color: WatchfaceColor) {
            context.getSharedPreferences(PREFS, Context.MODE_PRIVATE).edit { putString(KEY, color.name) }
        }
    }
}
