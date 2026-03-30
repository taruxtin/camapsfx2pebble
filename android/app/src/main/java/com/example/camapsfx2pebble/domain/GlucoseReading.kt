package com.example.camapsfx2pebble.domain

data class GlucoseReading(
    val timestamp: Long,
    val glucose: Double,
    val isAutoMode: Boolean
)