#pragma once
#include <pebble.h>

/*
Lower half (time and date) for the design study "mehr Abwechslung".

DESIGN_VARIANT selects the layout at compile time:
  0  current design: large time, date below (drawn by the text layers in diaface.c)
  1  Wechselzeile: the line below the time changes every minute
     (date, average of the last 4 h, time in range, steps, calendar week), dots show the position
  2  Tagesfarbe: minutes in an accent color that follows the time of day, thin day progress line
  3  Zeit im Ziel: date and share in range in one row, colored bar with low / in range / high of the last 4 h
  4  Analog: small analog clock left, digital time, date and steps right
*/
#ifndef DESIGN_VARIANT
#define DESIGN_VARIANT 0
#endif

typedef struct {
  const struct tm *time;
  bool clock_24h;
  const uint8_t *history;    // oldest first, mmol/l * 10, 0 = gap, 2 min per value
  int history_size;
  bool has_history;
  int low_threshold;         // target range, mmol/l * 10
  int high_threshold;
  int steps;                 // steps today, -1 = unknown
  GColor background;
} BottomState;

// true if the variant draws the lower half itself (time and date text layers are hidden)
bool ui_bottom_active(void);

void ui_bottom_draw(GContext *ctx, GRect bounds, const BottomState *s);
