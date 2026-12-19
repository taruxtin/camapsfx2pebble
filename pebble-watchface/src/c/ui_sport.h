#pragma once
#include <pebble.h>

/*
Sport view: replaces time and date in the lower part of the screen while a workout is running.
Layout: current pace as large main value, "min/km" below, distance and elapsed time in one line.
Before the first distance is known, the elapsed time is shown as main value.
While an alert is active, the alert box takes the place of "min/km" (see UI_SPORT_ALERT_Y).
The clock is shown in the status row of the glucose panel.
*/

// Height of the upper (glucose) part while the sport view is shown, so the lower part gets more room
#define UI_SPORT_TOP_HEIGHT 64

// Position of the alert box, relative to the top of the sport view (replaces the "min/km" line)
#define UI_SPORT_ALERT_Y 51
#define UI_SPORT_ALERT_HEIGHT 21

// Creates the (hidden) sport view layers in the area below top_height
void ui_sport_create(Layer *root, int top_height);
void ui_sport_destroy(void);

void ui_sport_set_visible(bool visible);

// Text color is chosen to be legible over the given background color
void ui_sport_set_background(GColor background);

// seconds: elapsed workout time, meters: distance, pace: seconds per km (0 = not yet known)
void ui_sport_update(int seconds, int meters, int pace);

// Hides "min/km" while the alert box is shown in its place
void ui_sport_set_alert(bool alert);
