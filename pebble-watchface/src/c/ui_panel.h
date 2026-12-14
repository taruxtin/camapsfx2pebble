#pragma once
#include <pebble.h>

/*
Glucose panel for the reworked designs (DESIGN_VARIANT 1-3): draws the whole upper part in one layer.

Layout from top to bottom:
- status row (watch battery, night moon, age of the value, phone battery), replaced by a colored
  alert banner while an alert is active ("HYPO  18 min") or the auto mode is off
- glucose value and trend arrow, never overlapped by the graph
- graph with the target range as a band, as far as there is room (hidden in the sport layout)
*/

#define DESIGN_VARIANT_CLASSIC 0  // previous design
#define DESIGN_VARIANT_CLEAR 1    // A: banner for alerts, graph below the value
#define DESIGN_VARIANT_SIGNAL 2   // B: like A, whole panel tinted in the alert color
#define DESIGN_VARIANT_GLUCOSE 3  // C: glucose first, large graph, small time at the bottom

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
  bool tinted;               // variant B: panel background in a light alert color
} PanelState;

// Same values as AlertType in diaface.c
#define PANEL_ALERT_HYPER 0
#define PANEL_ALERT_FALLING_URGENT 1
#define PANEL_ALERT_HYPO_MILD 2
#define PANEL_ALERT_HYPO_STRONG 3
#define PANEL_ALERT_NO_CONNECT 4
#define PANEL_ALERT_NO_VALUE 5
#define PANEL_ALERT_NONE 6

// Top of the graph inside the panel; below it the graph uses the remaining height
#define PANEL_GRAPH_TOP 62

void ui_panel_draw(GContext *ctx, GRect bounds, const PanelState *s);
