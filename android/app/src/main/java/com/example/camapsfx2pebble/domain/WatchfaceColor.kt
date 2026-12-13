package com.example.camapsfx2pebble.domain

import android.content.Context
import androidx.core.content.edit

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

        fun save(context: Context, color: WatchfaceColor) {
            context.getSharedPreferences(PREFS, Context.MODE_PRIVATE).edit { putString(KEY, color.name) }
        }
    }
}
