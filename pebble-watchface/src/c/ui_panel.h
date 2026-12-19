#pragma once
#include <pebble.h>

/*
Glucose panel: draws the whole upper part in one layer.

Layout from top to bottom:
- status row (watch battery, night moon, age of the value, phone battery), always visible;
  in the sport view the clock is shown in the middle, followed by the age of the value
  (alerts are drawn as a box on the border to the lower part with ui_panel_draw_alert, so they never hide the status row)
- glucose value and trend arrow, never overlapped by the graph
- graph with the target range as a band, behind the value (default) or below it
*/

typedef struct {
  int glucose;               // mmol/l * 10, 0 = no value
  bool no_connect;           // NO CONNECT alert: value shown as N/A
  int trend;                 // GlucoseTrend
  const uint8_t *history;    // oldest first, mmol/l * 10, 0 = gap
  int history_size;
  bool has_history;
  int alert;                 // AlertType, PANEL_ALERT_NONE = no alert
  const char *alert_label;
  int snooze_minutes;        // remaining snooze, 0 = not snoozed
  int age_minutes;           // age of the glucose value, -1 = unknown
  bool stale;                // value too old (shown red)
  int watch_battery;         // percent, -1 = unknown
  bool watch_charging;
  int phone_battery;         // percent, -1 = unknown
  bool auto_off;
  bool night;
  int low_threshold;         // target range for the graph band, mmol/l * 10
  int high_threshold;
  bool graph_below;          // graph below the value instead of behind it
  const char *clock;         // current time for the status row (sport view), NULL = not shown
} PanelState;

// Same values as AlertType in diaface.c
#define PANEL_ALERT_HYPER 0
#define PANEL_ALERT_FALLING_URGENT 1
#define PANEL_ALERT_HYPO_MILD 2
#define PANEL_ALERT_HYPO_STRONG 3
#define PANEL_ALERT_NO_CONNECT 4
#define PANEL_ALERT_NO_VALUE 5
#define PANEL_ALERT_NONE 6


void ui_panel_draw(GContext *ctx, GRect bounds, const PanelState *s);

// True if an alert or "AUTO OFF" has to be shown
bool ui_panel_has_alert(const PanelState *s);

// Colored alert label ("HYPO", "zZ 18'" on the right while snoozed) as a rounded box in rect.
// bg is the color around the box: if it is the same as the alert color, the box gets an outline.
void ui_panel_draw_alert(GContext *ctx, GRect rect, const PanelState *s, GColor bg);
