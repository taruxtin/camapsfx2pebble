package com.example.camapsfx2pebble.domain

internal fun linearRegression(points: List<Pair<Double, Double>>): Double {

        if (points.size < 2) return 0.0
        val xMean = points.map { it.first }.average()
        val yMean = points.map { it.second }.average()

        val num = points.sumOf { (it.first - xMean) * (it.second - yMean) }
        val den = points.sumOf { (it.first - xMean) * (it.first - xMean) }

        return if (den != 0.0) num / den else 0.0

}
enum class GlucoseTrend(val symbol: String) {
    DOUBLE_UP("↑↑"),
    SINGLE_UP("↑"),
    FORTY_FIVE_UP("↗"),
    FLAT("→"),
    FORTY_FIVE_DOWN("↘"),
    SINGLE_DOWN("↓"),
    DOUBLE_DOWN("↓↓"),
    NONE("?")
}

fun calculateTrend(history: List<GlucoseReading>): GlucoseTrend {
    val now = System.currentTimeMillis()
    val fifteenMinutesMs = 15 * 60_000L

    val recentData = history.filter { it.glucose > 0.0 && it.timestamp >= now - fifteenMinutesMs }
    if (recentData.size < 2 || (now - recentData.last().timestamp) > fifteenMinutesMs) {
        return GlucoseTrend.NONE
    }

    val startTime = recentData.first().timestamp
    val mathPoints = recentData.map { reading ->
        (reading.timestamp - startTime) / 60_000.0 to reading.glucose
    }
    val slope = linearRegression(mathPoints)

    return classifySlope(slope)
}

private fun classifySlope(slope: Double) = when {
    slope >= 0.17  -> GlucoseTrend.DOUBLE_UP
    slope >= 0.11  -> GlucoseTrend.SINGLE_UP
    slope >= 0.06  -> GlucoseTrend.FORTY_FIVE_UP
    slope <= -0.17 -> GlucoseTrend.DOUBLE_DOWN
    slope <= -0.11 -> GlucoseTrend.SINGLE_DOWN
    slope <= -0.06 -> GlucoseTrend.FORTY_FIVE_DOWN
    else           -> GlucoseTrend.FLAT
}