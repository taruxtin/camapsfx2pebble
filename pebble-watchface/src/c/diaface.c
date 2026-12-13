#include <pebble.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include "message_keys.auto.h"

// ============================================================================
// Macros & Constants
// ============================================================================
#define ALERT_FALLING_URGENT_SNOOZE_DURATION 1200 // seconds
#define ALERT_FALLING_URGENT_VIBE_PATTERN { .durations = (uint32_t []){ 400, 200, 400, 200, 400 }, .num_segments = 5 }
#define ALERT_FALLING_URGENT_INTERVAL 30000 // milliseconds
#define ALERT_FALLING_URGENT_THRESHOLD 45 // mol/l * 10 threshold to trigger falling urgent alert (with double down trend)
#define ALERT_FALLING_URGENT_HYSTERESIS 47 // mol/l * 10 threshold to clear falling urgent alert (with double down trend)

#define ALERT_HYPO_MILD_SNOOZE_DURATION 1200 // seconds
#define ALERT_HYPO_MILD_VIBE_PATTERN { .durations = (uint32_t []){ 150, 150, 150 }, .num_segments = 3 }
#define ALERT_HYPO_MILD_INTERVAL 30000 // milliseconds
#define ALERT_HYPO_MILD_THRESHOLD 40 // mol/l * 10 threshold to trigger hypo alert
#define ALERT_HYPO_MILD_HYSTERESIS 42 // mol/l * 10 threshold to clear hypo

#define ALERT_HYPO_STRONG_SNOOZE_DURATION 600 // seconds
#define ALERT_HYPO_STRONG_VIBE_PATTERN { .durations = (uint32_t []){ 1000, 100, 1000, 100, 1000, 100, 1000 }, .num_segments = 7 }
#define ALERT_HYPO_STRONG_INTERVAL 30000 // milliseconds
#define ALERT_HYPO_STRONG_THRESHOLD 31 // mol/l * 10 threshold to trigger strong hypo alert
#define ALERT_HYPO_STRONG_HYSTERESIS 33 // mol/l * 10 threshold to clear strong hypo alert

#define ALERT_HYPER_SNOOZE_DURATION 1800 // seconds
#define ALERT_HYPER_VIBE_PATTERN { .durations = (uint32_t []){ 600, 400, 150, 150, 150, 150 }, .num_segments = 6 }
#define ALERT_HYPER_INTERVAL 30000 // milliseconds
#define ALERT_HYPER_THRESHOLD 100 // mol/l * 10 threshold to trigger hyper alert
#define ALERT_HYPER_HYSTERESIS 95 // mol/l * 10 threshold to clear hyper alert

#define ALERT_NO_CONNECT_SNOOZE_DURATION 1800 // seconds
#define ALERT_NO_CONNECT_VIBE_PATTERN { .durations = (uint32_t []){ 500, 200, 500 }, .num_segments = 3 }
#define ALERT_NO_CONNECT_INTERVAL 30000 // milliseconds

#define ALERT_NO_VALUE_SNOOZE_DURATION 1800 // seconds
#define ALERT_NO_VALUE_VIBE_PATTERN { .durations = (uint32_t []){ 500, 200, 500 }, .num_segments = 3 }
#define ALERT_NO_VALUE_INTERVAL 30000 // milliseconds

#define NO_CONNECT_ESCALATION_TIME 300000 // milliseconds until escalating to no connect alert when no glucose value received
#define NO_CONNECT_FLAT_TREND_ESCALATION_TIME 600000 // milliseconds until escalating to no connect alert when trend is flat
#define NO_CONNECT_SINGLE_TREND_ESCALATION_TIME 300000 // milliseconds until escalating to no connect alert when trend is single up/down
#define NO_CONNECT_DOUBLE_TREND_ESCALATION_TIME 150000 // milliseconds until escalating to no connect alert when trend is double up/down

#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define HISTORY_SIZE 120

#define PERSIST_KEY_HISTORY 10
#define PERSIST_KEY_GLUCOSE 11
#define PERSIST_KEY_TREND 12
#define PERSIST_KEY_ALERT_TYPE 13
#define PERSIST_KEY_SNOOZE_TIME 14
#define PERSIST_KEY_UPDATE_TIME 15
#define PERSIST_KEY_WATCH_BATTERY 16
#define PERSIST_KEY_PHONE_BATTERY 17
#define PERSIST_KEY_GLUCOSE_RAW 18
#define PERSIST_KEY_AUTO_MODE_STATUS 19

// ============================================================================
// Types
// ============================================================================
typedef enum {
  TREND_DOUBLE_UP = 0,
  TREND_SINGLE_UP = 1,
  TREND_FORTY_FIVE_UP = 2,
  TREND_FLAT = 3,
  TREND_FORTY_FIVE_DOWN = 4,
  TREND_SINGLE_DOWN = 5,
  TREND_DOUBLE_DOWN = 6,
  TREND_NONE = 7
} GlucoseTrend;

typedef enum {
  ALERT_HYPER = 0,
  ALERT_FALLING_URGENT = 1,
  ALERT_HYPO_MILD = 2,
  ALERT_HYPO_STRONG = 3,
  ALERT_NO_CONNECT = 4,
  ALERT_NO_VALUE = 5,
  ALERT_NO_ALERT = 6
} AlertType;


// layer 
static Window *s_main_window;
static TextLayer *s_time_layer, *s_date_layer, *s_glucose_layer, *s_battery_watch_layer, *s_battery_phone_layer, *s_alert_layer, *s_auto_mode_layer, *s_snooze_layer, *s_pace_layer;
static Layer *s_trend_layer, *s_graph_layer;

// buffer to hold the displayed text 
static char s_glucose_buffer[16], s_battery_watch_buffer[16], s_battery_phone_buffer[16], s_alert_buffer[32], s_auto_mode_buffer[16], s_snooze_buffer[16];

// timers
static AppTimer *s_missing_glucose_timer = NULL;
static AppTimer *s_missing_glucose_timer_escalate = NULL;
static AppTimer *s_alert_timer = NULL;
static AppTimer *s_no_value_alert_timer = NULL;

// state variables
static int32_t s_glucose = 0;
static GlucoseTrend s_trend = TREND_NONE;
static uint8_t s_history[HISTORY_SIZE];
static bool s_auto_mode = false;
static int s_watch_battery = -1;
static int s_phone_battery = -1;

static bool s_has_history = false;
static time_t s_update_time = 0;
static time_t s_snooze_time = 0;
static time_t s_last_watch_battery_alert_time = 0;
static time_t s_last_phone_battery_alert_time = 0;

static time_t s_fitness_update_time = 0;
static int s_fitness_meters = 0;
static int s_fitness_seconds = 0;
static int s_fitness_pace = 0; // current pace in seconds per km, 0 = not yet known (shown as --:--)

// Ring buffer of (elapsed seconds, meters) samples, one per received distance increase, for the current pace
#define PACE_WINDOW_SECONDS 60 // pace is calculated over at least this time span (smoothing)
#define PACE_SAMPLES 64
#define PACE_WORKOUT_START_SECONDS 10 // the phone always sends during the first seconds of a workout
static int s_pace_sample_seconds[PACE_SAMPLES];
static int s_pace_sample_meters[PACE_SAMPLES];
static int s_pace_sample_count = 0; // total samples added since reset
static bool s_pace_anchored = false; // true if the workout start (0 s, 0 m) is the first sample

static AlertType s_alert_type = ALERT_NO_ALERT;

static int s_tap_count = 0;
static uint64_t s_last_tap_time = 0;

// ============================================================================
// Fitness pace
// ============================================================================
static void reset_pace() {
  s_pace_sample_count = 0;
  s_pace_anchored = false;
  s_fitness_pace = 0;
}

static void store_pace_sample(int seconds, int meters) {
  int idx = s_pace_sample_count % PACE_SAMPLES;
  s_pace_sample_seconds[idx] = seconds;
  s_pace_sample_meters[idx] = meters;
  s_pace_sample_count++;
}

/*
Called with every received workout time. At the start of a workout the start point (0 s, 0 m) is added,
so the pace is available right away (average since start, which is the current pace at this point).
If the watchface starts during a running workout there is no start point: the pace stays unknown (--:--)
until PACE_WINDOW_SECONDS of own data are collected.
*/
static void pace_on_workout_seconds(int seconds) {
  // A clearly smaller time means a new workout was started
  if (seconds + 30 < s_fitness_seconds) reset_pace();

  if (s_pace_sample_count == 0 && seconds < PACE_WORKOUT_START_SECONDS) {
    store_pace_sample(0, 0);
    s_pace_anchored = true;
  }
}

/*
Adds a sample at a distance increase and calculates the current pace from the newest sample
and the newest older sample that is at least PACE_WINDOW_SECONDS back.
*/
static void add_pace_sample(int seconds, int meters) {
  store_pace_sample(seconds, meters);
  int newest = (s_pace_sample_count - 1) % PACE_SAMPLES;

  int available = s_pace_sample_count < PACE_SAMPLES ? s_pace_sample_count : PACE_SAMPLES;
  int ref = -1;
  bool window_reached = false;
  for (int back = 1; back < available; back++) {
    ref = (newest - back + PACE_SAMPLES) % PACE_SAMPLES;
    if (seconds - s_pace_sample_seconds[ref] >= PACE_WINDOW_SECONDS) {
      window_reached = true;
      break;
    }
  }

  // Window not yet full: only use the oldest sample if it is the workout start, or if the buffer is full
  bool anchor_in_buffer = s_pace_anchored && s_pace_sample_count <= PACE_SAMPLES;
  if (ref < 0 || !(window_reached || anchor_in_buffer || s_pace_sample_count > PACE_SAMPLES)) {
    s_fitness_pace = 0;
    return;
  }

  int d_meters = meters - s_pace_sample_meters[ref];
  int d_seconds = seconds - s_pace_sample_seconds[ref];
  if (d_meters > 0 && d_seconds > 0) s_fitness_pace = (d_seconds * 1000) / d_meters;
}

// ============================================================================
// UI Updates
// ============================================================================
static int get_snooze_duration(AlertType type) {
  switch(type) {
    case ALERT_FALLING_URGENT: return ALERT_FALLING_URGENT_SNOOZE_DURATION;
    case ALERT_HYPO_MILD: return ALERT_HYPO_MILD_SNOOZE_DURATION;
    case ALERT_HYPO_STRONG: return ALERT_HYPO_STRONG_SNOOZE_DURATION;
    case ALERT_HYPER: return ALERT_HYPER_SNOOZE_DURATION;
    case ALERT_NO_CONNECT: return ALERT_NO_CONNECT_SNOOZE_DURATION;
    case ALERT_NO_VALUE: return ALERT_NO_VALUE_SNOOZE_DURATION;
    default: return 1200;
  }
}

static int get_alert_interval(AlertType type) {
  switch(type) {
    case ALERT_FALLING_URGENT: return ALERT_FALLING_URGENT_INTERVAL;
    case ALERT_HYPO_MILD: return ALERT_HYPO_MILD_INTERVAL;
    case ALERT_HYPO_STRONG: return ALERT_HYPO_STRONG_INTERVAL;
    case ALERT_HYPER: return ALERT_HYPER_INTERVAL;
    case ALERT_NO_CONNECT: return ALERT_NO_CONNECT_INTERVAL;
    case ALERT_NO_VALUE: return ALERT_NO_VALUE_INTERVAL;
    default: return 30000;
  }
}

/*
Time in milliseconds without a new glucose value until the value is shown as stale (red) and escalation starts.
The faster the glucose changes, the shorter the timeout.
*/
static int32_t get_missing_glucose_timeout() {
  switch(s_trend) {
    case TREND_FLAT: return NO_CONNECT_FLAT_TREND_ESCALATION_TIME;
    case TREND_FORTY_FIVE_UP:
    case TREND_FORTY_FIVE_DOWN:
    case TREND_SINGLE_UP:
    case TREND_SINGLE_DOWN: return NO_CONNECT_SINGLE_TREND_ESCALATION_TIME;
    case TREND_DOUBLE_UP:
    case TREND_DOUBLE_DOWN: return NO_CONNECT_DOUBLE_TREND_ESCALATION_TIME;
    default: return NO_CONNECT_ESCALATION_TIME;
  }
}

static void update_alert_label_ui() {
  if (s_alert_type == ALERT_NO_ALERT) {
    text_layer_set_text(s_alert_layer, "");
    return;
  }

  char *label = "ALERT";
  switch (s_alert_type) {
    case ALERT_HYPO_STRONG: label = "HYPO!!"; break;
    case ALERT_HYPER: label = "HIGH"; break;
    case ALERT_HYPO_MILD: label = "HYPO"; break;
    case ALERT_FALLING_URGENT: label = "!!!"; break;
    case ALERT_NO_CONNECT: label = "NO CONNECT"; break;
    case ALERT_NO_VALUE: label = "NO VALUE"; break;
    default: break;
  }
  text_layer_set_text(s_alert_layer, label);
}

static void update_snooze_timer_ui() {
  if (s_alert_type == ALERT_NO_ALERT || s_snooze_time == 0) {
    text_layer_set_text(s_snooze_layer, "");
    return;
  }

  int remains = (get_snooze_duration(s_alert_type) - (time(NULL) - s_snooze_time)) / 60;
  if (remains > 0) {
    snprintf(s_snooze_buffer, sizeof(s_snooze_buffer), "%d min", remains);
    text_layer_set_text(s_snooze_layer, s_snooze_buffer);
  } else {
    text_layer_set_text(s_snooze_layer, "");
  }
}

static void update_glucose_ui() {
  if (s_alert_type == ALERT_NO_CONNECT) {
    text_layer_set_text(s_glucose_layer, "N/A");
  } else if (s_glucose > 0) {
    snprintf(s_glucose_buffer, sizeof(s_glucose_buffer), "%d.%d", (int)(s_glucose / 10), abs((int)(s_glucose % 10)));
    text_layer_set_text(s_glucose_layer, s_glucose_buffer);
  } else {
    text_layer_set_text(s_glucose_layer, "---");
  }

  // Set color based on freshness
  int32_t timer_time = get_missing_glucose_timeout();
  if (s_update_time > 0 && (time(NULL) - s_update_time) > timer_time / 1000) {
    text_layer_set_text_color(s_glucose_layer, GColorRed);
  } else {
    text_layer_set_text_color(s_glucose_layer, GColorBlack);
  }
}

static void update_battery_ui() {
  if (s_phone_battery >= 0) {
    text_layer_set_text_color(s_battery_phone_layer, (s_phone_battery <= 20) ? GColorRed : GColorBlack);
    snprintf(s_battery_phone_buffer, sizeof(s_battery_phone_buffer), "%d%%", s_phone_battery);
    text_layer_set_text(s_battery_phone_layer, s_battery_phone_buffer);
  }
}

static void update_auto_mode_ui() {
  text_layer_set_text(s_auto_mode_layer, s_auto_mode ? "" : "OFF");
}


// Sport mode layout prototype. 0 = current layout, 1 = A (compact time, /km),
// 2 = B (pace as main value), 3 = C (B + smaller graph area)
#ifndef SPORT_VARIANT
#define SPORT_VARIANT 0
#endif

static void apply_fitness_layout(bool on) {
#if SPORT_VARIANT > 0
  Layer *root = window_get_root_layer(s_main_window);
  GRect b = layer_get_bounds(root);
  int top = (on && SPORT_VARIANT == 3) ? 64 : b.size.h / 2;
  layer_set_frame(s_graph_layer, GRect(0, 0, b.size.w, top));
  layer_set_frame(s_trend_layer, GRect(b.size.w - 50, 0, 35, top));
  layer_set_frame(text_layer_get_layer(s_glucose_layer), GRect(0, (on && SPORT_VARIANT == 3) ? 8 : 15, b.size.w - 35, 50));
  layer_set_frame(text_layer_get_layer(s_alert_layer), GRect(5, top - 18, b.size.w, 15));
  layer_set_frame(text_layer_get_layer(s_snooze_layer), GRect(b.size.w - 50, top - 18, 45, 15));
  if (!on) {
    layer_set_frame(text_layer_get_layer(s_time_layer), GRect(0, top + 5, b.size.w, 50));
    layer_set_frame(text_layer_get_layer(s_pace_layer), GRect(0, b.size.h - 55, b.size.w, 30));
    layer_set_frame(text_layer_get_layer(s_date_layer), GRect(0, b.size.h - 32, b.size.w, 30));
    text_layer_set_font(s_pace_layer, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD));
    text_layer_set_font(s_time_layer, fonts_get_system_font(FONT_KEY_BITHAM_42_BOLD));
    return;
  }
  if (SPORT_VARIANT == 1) {
    text_layer_set_font(s_time_layer, fonts_get_system_font(FONT_KEY_LECO_32_BOLD_NUMBERS));
    layer_set_frame(text_layer_get_layer(s_time_layer), GRect(0, top - 2, b.size.w, 40));
    layer_set_frame(text_layer_get_layer(s_pace_layer), GRect(0, top + 31, b.size.w, 30));
    layer_set_frame(text_layer_get_layer(s_date_layer), GRect(0, top + 54, b.size.w, 30));
  } else {
    // big pace in the time layer, "min/km" label in the pace layer, "km  time" in the date layer
    int space = b.size.h - top;
    text_layer_set_font(s_time_layer, fonts_get_system_font(SPORT_VARIANT == 3 ? FONT_KEY_LECO_42_NUMBERS : FONT_KEY_LECO_36_BOLD_NUMBERS));
    text_layer_set_font(s_pace_layer, fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD));
    layer_set_frame(text_layer_get_layer(s_time_layer), GRect(0, top + (SPORT_VARIANT == 3 ? 6 : 2), b.size.w, 46));
    layer_set_frame(text_layer_get_layer(s_pace_layer), GRect(0, top + (SPORT_VARIANT == 3 ? 50 : 40), b.size.w, 18));
    layer_set_frame(text_layer_get_layer(s_date_layer), GRect(0, top + space - 30, b.size.w, 30));
  }
#else
  (void)on;
#endif
}

static void update_time_and_fitness_ui() {
  static char time_text[10], date_text[16];

  if(s_fitness_update_time > 0) { // We are in fitness mode, show fitness data instead of time and date
    static char pace_text[16]; 

#if SPORT_VARIANT == 0
    if (s_fitness_seconds) { // Show elapsed time
      
      s_fitness_seconds = s_fitness_seconds + 1; 
  
      int hours = s_fitness_seconds / 3600;
      int minutes = (s_fitness_seconds % 3600) / 60;
      int seconds = s_fitness_seconds % 60;
      snprintf(time_text, sizeof(time_text), "%02d:%02d:%02d", hours, minutes, seconds);
      text_layer_set_text(s_time_layer, time_text);
    } else
        text_layer_set_text(s_time_layer, "");
    
    if (s_fitness_meters) { // Show distance 
      int km = s_fitness_meters / 1000;
      snprintf(date_text, sizeof(date_text), "%d.%02d km", km, (s_fitness_meters % 1000) / 10);
      text_layer_set_text(s_date_layer, date_text);
    }  else
        text_layer_set_text(s_date_layer, "");

    if(s_fitness_seconds > 0 && s_fitness_meters > 0) { // Show pace
      if (s_fitness_pace > 0) {
        int pace_minutes = s_fitness_pace / 60;
        int pace_seconds = s_fitness_pace % 60;
        snprintf(pace_text, sizeof(pace_text), "%d:%02d pace", pace_minutes, pace_seconds);
        text_layer_set_text(s_pace_layer, pace_text);
      } else
        text_layer_set_text(s_pace_layer, "--:-- pace");
    } else
        text_layer_set_text(s_pace_layer, "");
    
#else
    static char dur_text[16], pace_num[16];
    if (s_fitness_seconds) s_fitness_seconds = s_fitness_seconds + 1;
    int hours = s_fitness_seconds / 3600, minutes = (s_fitness_seconds % 3600) / 60, seconds = s_fitness_seconds % 60;
    if (hours > 0) snprintf(dur_text, sizeof(dur_text), "%d:%02d:%02d", hours, minutes, seconds);
    else snprintf(dur_text, sizeof(dur_text), "%d:%02d", minutes, seconds);
    bool has_pace = s_fitness_seconds > 0 && s_fitness_meters > 0;
    if (s_fitness_pace > 0) snprintf(pace_num, sizeof(pace_num), "%d:%02d", s_fitness_pace / 60, s_fitness_pace % 60);
    else snprintf(pace_num, sizeof(pace_num), "--:--");
    int km = s_fitness_meters / 1000, dec = (s_fitness_meters % 1000) / 10;

    if (SPORT_VARIANT == 1) {
      text_layer_set_text(s_time_layer, s_fitness_seconds ? dur_text : "");
      if (has_pace) { snprintf(pace_text, sizeof(pace_text), "%s /km", pace_num); text_layer_set_text(s_pace_layer, pace_text); }
      else text_layer_set_text(s_pace_layer, "");
      if (s_fitness_meters) { snprintf(date_text, sizeof(date_text), "%d.%02d km", km, dec); text_layer_set_text(s_date_layer, date_text); }
      else text_layer_set_text(s_date_layer, "");
    } else {
      text_layer_set_text(s_time_layer, has_pace ? pace_num : (s_fitness_seconds ? dur_text : ""));
      text_layer_set_text(s_pace_layer, has_pace ? "min/km" : "");
      static char short_dur[12];  // with hours: h:mm without seconds, so the line fits
      if (hours > 0) snprintf(short_dur, sizeof(short_dur), "%d:%02d", hours, minutes);
      else snprintf(short_dur, sizeof(short_dur), "%d:%02d", minutes, seconds);
      if (has_pace) { snprintf(date_text, sizeof(date_text), "%d.%02d km  %s", km, dec, short_dur); text_layer_set_text(s_date_layer, date_text); }
      else text_layer_set_text(s_date_layer, "");
    }
#endif

    if (time(NULL) - s_fitness_update_time > 15) { // If fitness data is older than 15 seconds, deactivate fitness mode
      s_fitness_seconds = 0;
      s_fitness_meters = 0;
      s_fitness_update_time = 0;
      reset_pace();
      text_layer_set_text(s_pace_layer, "");
      text_layer_set_text(s_date_layer, "");
      text_layer_set_text(s_time_layer, "");
      tick_timer_service_unsubscribe();
      tick_timer_service_subscribe(MINUTE_UNIT, (TickHandler)update_time_and_fitness_ui);
      text_layer_set_font(s_time_layer, fonts_get_system_font(FONT_KEY_BITHAM_42_BOLD));
      apply_fitness_layout(false);
      update_time_and_fitness_ui();
    }
      
  } else {
    time_t temp = time(NULL);
    struct tm *tick_time = localtime(&temp);

    strftime(time_text, sizeof(time_text), clock_is_24h_style() ? "%H:%M" : "%I:%M", tick_time);
    text_layer_set_text(s_time_layer, time_text);

    strftime(date_text, sizeof(date_text), "%d.%m.%Y", tick_time);
    text_layer_set_text(s_date_layer, date_text);
  }
}


/*
Called via the s_alert_timer every ALERT_*_INTERVAL as long as the respective alert is active.
*/
static void alert_handler(void *data) {

  // If no alert, do nothing. This can happen when the alert is cleared while the timer callback is still pending.
  if (s_alert_type == ALERT_NO_ALERT) {
    s_alert_timer = NULL;
    return;
  }

  time_t seconds_since_snooze = time(NULL) - s_snooze_time;
  int snooze_limit = get_snooze_duration(s_alert_type);

  // Trigger vibration pattern if snooze time has passed
  if (seconds_since_snooze > snooze_limit) {
    switch(s_alert_type) {
      case ALERT_FALLING_URGENT: vibes_enqueue_custom_pattern((VibePattern) ALERT_FALLING_URGENT_VIBE_PATTERN); break;
      case ALERT_HYPO_MILD: vibes_enqueue_custom_pattern((VibePattern) ALERT_HYPO_MILD_VIBE_PATTERN); break;
      case ALERT_HYPO_STRONG: vibes_enqueue_custom_pattern((VibePattern) ALERT_HYPO_STRONG_VIBE_PATTERN); break;
      case ALERT_HYPER: vibes_enqueue_custom_pattern((VibePattern) ALERT_HYPER_VIBE_PATTERN); break;
      case ALERT_NO_CONNECT: vibes_enqueue_custom_pattern((VibePattern) ALERT_NO_CONNECT_VIBE_PATTERN); break;
      case ALERT_NO_VALUE: vibes_enqueue_custom_pattern((VibePattern) ALERT_NO_VALUE_VIBE_PATTERN); break;
      default: break;
    }
  }

  s_alert_timer = app_timer_register(get_alert_interval(s_alert_type), alert_handler, NULL);
  update_alert_label_ui();
  update_snooze_timer_ui();
}

/*
Called when a glucose value of 0 is received and after 30 seconds of still having a glucose value of 0 to trigger the no value alert.
*/

static void no_value_alert_timer_callback(void *data) {
  s_no_value_alert_timer = NULL;
  if (s_glucose == 0 && s_alert_type != ALERT_NO_VALUE) {
    // Stop the timer of a previous alert, otherwise two alert timers would run in parallel
    if (s_alert_timer) {
      app_timer_cancel(s_alert_timer);
      s_alert_timer = NULL;
    }
    s_snooze_time = 0;
    s_alert_type = ALERT_NO_VALUE;
    alert_handler(NULL);
  }
}

/*
Called every time a new glucose value is received to check if alert conditions are met and to trigger the corresponding alert.
*/
static void check_and_trigger_alert() {
  AlertType old_type = s_alert_type;
  AlertType new_type = ALERT_NO_ALERT;
  
  // 1. Determine new alert type based on current glucose and trend

  // Evaluate alert condition based on current thresholds
  if(s_glucose == 0) {
    if (old_type == ALERT_NO_VALUE) {
      new_type = ALERT_NO_VALUE;
    } else {
      if (s_no_value_alert_timer == NULL) {
        s_no_value_alert_timer = app_timer_register(30000, no_value_alert_timer_callback, NULL);
      }
      new_type = old_type; // Behalte aktuellen Alarmzustand bei während wir auf den 0-Wert-Timer warten
    }
  } else {
    if (s_no_value_alert_timer) {
      app_timer_cancel(s_no_value_alert_timer);
      s_no_value_alert_timer = NULL;
    }
    
    if(s_glucose < ALERT_HYPO_STRONG_THRESHOLD) new_type = ALERT_HYPO_STRONG;
    else if(s_glucose < ALERT_HYPO_MILD_THRESHOLD) new_type = ALERT_HYPO_MILD;
    else if(s_trend == TREND_DOUBLE_DOWN && s_glucose < ALERT_FALLING_URGENT_THRESHOLD) new_type = ALERT_FALLING_URGENT;
    else if(s_glucose > ALERT_HYPER_THRESHOLD) new_type = ALERT_HYPER;
    else new_type = ALERT_NO_ALERT;
  }

  // 2. Apply hysteresis to prevent alert flapping and to keep snooze active until we are safely away from the threshold.
  bool stay_in_old = false;
  if (old_type != ALERT_NO_ALERT && old_type != ALERT_NO_VALUE  && new_type != old_type) {
    // If the situation improves, check if we are still within the buffer zone.
    if (old_type == ALERT_HYPO_STRONG && new_type == ALERT_HYPO_MILD && s_glucose < ALERT_HYPO_STRONG_HYSTERESIS) stay_in_old = true;
    else if (old_type == ALERT_HYPO_MILD && new_type == ALERT_NO_ALERT && s_glucose < ALERT_HYPO_MILD_HYSTERESIS) stay_in_old = true;
    else if (old_type == ALERT_HYPO_STRONG && new_type == ALERT_NO_ALERT && s_glucose < ALERT_HYPO_MILD_HYSTERESIS) stay_in_old = true;
    else if (old_type == ALERT_FALLING_URGENT && new_type == ALERT_NO_ALERT && (s_glucose < ALERT_FALLING_URGENT_HYSTERESIS && s_trend == TREND_DOUBLE_DOWN)) stay_in_old = true;
    else if (old_type == ALERT_HYPER && new_type == ALERT_NO_ALERT && s_glucose > ALERT_HYPER_HYSTERESIS) stay_in_old = true;
  }

  if (!stay_in_old) {
    s_alert_type = new_type;
  }

  // 3. Show/Hide alert display and snooze, start/stop timers 
  if(s_alert_type != ALERT_NO_ALERT && s_alert_type != old_type) { // New alert or alert type changed
    if (s_alert_timer) app_timer_cancel(s_alert_timer);
    
    // Reset snooze, except when changing from strong hypo to mild hypo, which is a common scenario when treating a hypo and we don't want to lose the snooze time in this case.
    if (old_type == ALERT_NO_ALERT || !(s_alert_type == ALERT_HYPO_MILD && old_type == ALERT_HYPO_STRONG)) s_snooze_time = 0;

    // Start alert timer for vibrations and snooze updates
    alert_handler(NULL);
  } else if (s_alert_type == ALERT_NO_ALERT && old_type != ALERT_NO_ALERT) { // Alert cleared
    if (s_alert_timer) { 
      app_timer_cancel(s_alert_timer);
      s_alert_timer = NULL;
    }
    s_snooze_time = 0;
    update_alert_label_ui();
    update_snooze_timer_ui();
  }
}

/* 
Called when the glucose value has not been updated for a certain since the first escalation step (missing_glucose_timer_callback) to escalate to a no connect alert.
*/
static void no_connect_timer_escalate_callback(void *data) {
  s_missing_glucose_timer_escalate = NULL;
  s_glucose = 0;
  s_trend = TREND_NONE; 
  s_has_history = false;

  if(s_alert_type != ALERT_NO_ALERT) {
    if (s_alert_timer) app_timer_cancel(s_alert_timer);
    s_alert_timer = NULL;
    s_snooze_time = 0; 
  }

  s_alert_type = ALERT_NO_CONNECT;

  layer_mark_dirty(s_trend_layer);
  layer_mark_dirty(s_graph_layer);
  update_glucose_ui();
  alert_handler(NULL);
}

/*
Called when the glucose value has not been updated for a certain time (depending on the trend) to escalate to a no connect alert.
Change the glucose display to red and start the escalate timer. If the glucose value is updated in the meantime, the timer will be canceled and the alert will not be triggered.
*/
static void missing_glucose_timer_callback(void *data) {
  s_missing_glucose_timer = NULL;
  update_glucose_ui();

  s_missing_glucose_timer_escalate = app_timer_register(NO_CONNECT_ESCALATION_TIME, no_connect_timer_escalate_callback, NULL); 
}




static void battery_callback(BatteryChargeState state) {
  s_watch_battery = state.charge_percent;

  if(s_watch_battery <= 10) {
    if(time(NULL) - s_last_watch_battery_alert_time > 5 * 3600) {  // Alert at most once every 5 hours
      s_last_watch_battery_alert_time = time(NULL);
      vibes_double_pulse();
    }
    text_layer_set_text_color(s_battery_watch_layer, GColorRed);
  } else text_layer_set_text_color(s_battery_watch_layer, GColorBlack);
  if(state.is_charging) {
    snprintf(s_battery_watch_buffer, sizeof(s_battery_watch_buffer), "%d%%+", s_watch_battery);
  } else {  
    snprintf(s_battery_watch_buffer, sizeof(s_battery_watch_buffer), "%d%%", s_watch_battery);
  }
  text_layer_set_text(s_battery_watch_layer, s_battery_watch_buffer);
}

static void snooze() {
  if(s_alert_type == ALERT_NO_ALERT) return; 
  
  int snooze_limit = ALERT_FALLING_URGENT_SNOOZE_DURATION; // Default, will be overridden
  if(s_alert_type == ALERT_NO_CONNECT) snooze_limit = ALERT_NO_CONNECT_SNOOZE_DURATION;
  else if(s_alert_type == ALERT_NO_VALUE) snooze_limit = ALERT_NO_VALUE_SNOOZE_DURATION;
  else if  (s_alert_type == ALERT_HYPO_STRONG) snooze_limit =  ALERT_HYPO_STRONG_SNOOZE_DURATION;
  else if (s_alert_type == ALERT_HYPO_MILD) snooze_limit = ALERT_HYPO_MILD_SNOOZE_DURATION;
  else if (s_alert_type == ALERT_FALLING_URGENT) snooze_limit = ALERT_FALLING_URGENT_SNOOZE_DURATION;
  else if (s_alert_type == ALERT_HYPER) snooze_limit = ALERT_HYPER_SNOOZE_DURATION;

  int remains = (snooze_limit - (time(NULL) - s_snooze_time)) / 60;
  if(remains > 0) return; // Still in snooze period
  
  s_snooze_time = time(NULL);
  vibes_long_pulse();

  update_snooze_timer_ui();
}

static void tap_handler(AccelAxisType axis, int32_t direction) {
  time_t s; uint16_t ms;
  time_ms(&s, &ms);
  uint64_t now = ((uint64_t)s * 1000) + ms;

  if (now - s_last_tap_time < 1500) s_tap_count++;
  else s_tap_count = 1;

  s_last_tap_time = now;
  
  if (s_tap_count >= 3) { 
    s_tap_count = 0;
    snooze();
  }
}

// ============================================================================
// Drawing 
// ============================================================================
static void graph_layer_update_proc(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);
  graphics_context_set_fill_color(ctx, GColorWhite);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);

  //Draw Graph
  if (s_has_history) {

    uint8_t upper = 155; 
    for (int i = 0; i < HISTORY_SIZE; i++) if (s_history[i] > upper) upper = s_history[i];

    graphics_context_set_stroke_width(ctx, 1);
    graphics_context_set_stroke_color(ctx, GColorLightGray);
    graphics_draw_line(ctx, GPoint(0 , bounds.size.h - (40* bounds.size.h / upper)), GPoint(bounds.size.w , bounds.size.h - (40 * bounds.size.h / upper)));
    graphics_draw_line(ctx, GPoint(0 , bounds.size.h - (100 * bounds.size.h / upper)), GPoint(bounds.size.w , bounds.size.h - (100 *  bounds.size.h / upper)));

    graphics_context_set_stroke_width(ctx, 2);
    for (int i = 0; i < 119; i++) {
      if (s_history[i] == 0 || s_history[i+1] == 0) continue;
      graphics_context_set_stroke_color(ctx, (s_history[i+1] >= 40 && s_history[i+1] <= 100) ? GColorBlue : GColorOrange);
      graphics_draw_line(ctx, 
        GPoint(i * bounds.size.w / 119, bounds.size.h - (s_history[i] * bounds.size.h / upper)), 
        GPoint((i + 1) * bounds.size.w / 119, bounds.size.h - (s_history[i+1] * bounds.size.h / upper))
      );
    }
  }
}

static void draw_arrow_head(GContext *ctx, GPoint end, int dx, int dy) {
  graphics_draw_line(ctx, end, GPoint(end.x - dx - dy, end.y - dy + dx));
  graphics_draw_line(ctx, end, GPoint(end.x - dx + dy, end.y - dy - dx));
}

static void trend_layer_update_proc(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);
  graphics_context_set_stroke_width(ctx, 5);
  int xc = bounds.size.w / 2, yc = bounds.size.h / 2, r = 15; 

  switch(s_trend) {
    case TREND_DOUBLE_UP:
      graphics_context_set_stroke_color(ctx, GColorRed);
      graphics_draw_line(ctx, GPoint(xc-4, yc+r), GPoint(xc-4, yc-r)); draw_arrow_head(ctx, GPoint(xc-4, yc-r), 0, -5);
      graphics_draw_line(ctx, GPoint(xc+4, yc+r), GPoint(xc+4, yc-r)); draw_arrow_head(ctx, GPoint(xc+4, yc-r), 0, -5);
      break;
    case TREND_SINGLE_UP:
      graphics_context_set_stroke_color(ctx, GColorBlack);
      graphics_draw_line(ctx, GPoint(xc, yc+r), GPoint(xc, yc-r)); draw_arrow_head(ctx, GPoint(xc, yc-r), 0, -5);
      break;
    case TREND_FORTY_FIVE_UP:
      graphics_context_set_stroke_color(ctx, GColorBlack);
      graphics_draw_line(ctx, GPoint(xc-r/1.4, yc+r/1.4), GPoint(xc+r/1.4, yc-r/1.4)); draw_arrow_head(ctx, GPoint(xc+r/1.4, yc-r/1.4), 4, -4);
      break;
    case TREND_FLAT:
      graphics_context_set_stroke_color(ctx, GColorBlack);
      graphics_draw_line(ctx, GPoint(xc-r, yc), GPoint(xc+r, yc)); draw_arrow_head(ctx, GPoint(xc+r, yc), 6, 0);
      break;
    case TREND_FORTY_FIVE_DOWN:
      graphics_context_set_stroke_color(ctx, GColorBlack);
      graphics_draw_line(ctx, GPoint(xc-r/1.4, yc-r/1.4), GPoint(xc+r/1.4, yc+r/1.4)); draw_arrow_head(ctx, GPoint(xc+r/1.4, yc+r/1.4), 4, 4);
      break;
    case TREND_SINGLE_DOWN:
      graphics_context_set_stroke_color(ctx, GColorBlack);
      graphics_draw_line(ctx, GPoint(xc, yc-r), GPoint(xc, yc+r)); draw_arrow_head(ctx, GPoint(xc, yc+r), 0, 5);
      break;
    case TREND_DOUBLE_DOWN:
      graphics_context_set_stroke_color(ctx, GColorRed);
      graphics_draw_line(ctx, GPoint(xc-4, yc-r), GPoint(xc-4, yc+r)); draw_arrow_head(ctx, GPoint(xc-4, yc+r), 0, 5);
      graphics_draw_line(ctx, GPoint(xc+4, yc-r), GPoint(xc+4, yc+r)); draw_arrow_head(ctx, GPoint(xc+4, yc+r), 0, 5);
      break;
    default: break;
  }
}

// ============================================================================
// AppMessage Handling
// ============================================================================

static void activate_fitness_mode() {
  tick_timer_service_unsubscribe();
  text_layer_set_font(s_time_layer, fonts_get_system_font(FONT_KEY_LECO_26_BOLD_NUMBERS_AM_PM));
  tick_timer_service_subscribe(SECOND_UNIT, (TickHandler) update_time_and_fitness_ui);
  apply_fitness_layout(true);
  update_time_and_fitness_ui();
}

static void inbox_received_callback(DictionaryIterator *iter, void *context) {

  // Handle Message: Trend
  // Must be handled before the glucose value, because alert checks and timeouts depend on the current trend
  Tuple *trend_t = dict_find(iter, MESSAGE_KEY_TREND);
  if(trend_t) {
    GlucoseTrend old = s_trend;
    s_trend = (GlucoseTrend)trend_t->value->int32;
    layer_mark_dirty(s_trend_layer);

    if(s_trend == TREND_DOUBLE_DOWN && old != TREND_DOUBLE_DOWN) vibes_double_pulse();
  }

  // Handle Message: Glucose Value
  Tuple *glucose_t = dict_find(iter, MESSAGE_KEY_GLUCOSE_VALUE);
  if(glucose_t) {
    s_glucose = glucose_t->value->int32;
    s_update_time = time(NULL);

    if (s_missing_glucose_timer) {
      app_timer_cancel(s_missing_glucose_timer);
      s_missing_glucose_timer = NULL;
    }
    if (s_missing_glucose_timer_escalate) {
      app_timer_cancel(s_missing_glucose_timer_escalate);
      s_missing_glucose_timer_escalate = NULL;
    }
    
    int32_t timer_time = get_missing_glucose_timeout();
    s_missing_glucose_timer = app_timer_register(timer_time, missing_glucose_timer_callback, NULL);

    update_glucose_ui();
    check_and_trigger_alert();
  }

  // Handle Message: History
  Tuple *history_t = dict_find(iter, MESSAGE_KEY_HISTORY);
  if(history_t) {
    memcpy(s_history, history_t->value->data, HISTORY_SIZE);
    s_has_history = true;
    layer_mark_dirty(s_graph_layer);
  }

  // Handle Message: Phone Battery
  Tuple *phone_batt_t = dict_find(iter, MESSAGE_KEY_PHONE_BATTERY);
  if(phone_batt_t) {
    s_phone_battery = phone_batt_t->value->int32;
    update_battery_ui();
  
    if(s_phone_battery <= 20) {
      if(time(NULL) - s_last_phone_battery_alert_time > 3600) { // Alert at most once per hour
        s_last_phone_battery_alert_time = time(NULL);
        vibes_double_pulse();
      }
    }
  }

  // Handle Message: Auto Mode State
  Tuple *auto_mode_t = dict_find(iter, MESSAGE_KEY_AUTO_MODE_STATUS);
  if(auto_mode_t) {
    bool old_state = s_auto_mode;
    s_auto_mode = auto_mode_t->value->int8 == 1;
    update_auto_mode_ui();
    
    if(!s_auto_mode && old_state) {
      vibes_double_pulse(); 
    }
  }

  // Handle Message: Snooze
  Tuple *snooze_t = dict_find(iter, MESSAGE_KEY_SNOOZE);
  if(snooze_t) {
    snooze();
  }

  // Handle Message: Fitness Seconds
  // We only get updates every 15 seconds
  Tuple *fitness_seconds_t = dict_find(iter, MESSAGE_KEY_FITNESS_SECONDS);
  if(fitness_seconds_t) {

    int fitness_seconds = fitness_seconds_t->value->int32;
    pace_on_workout_seconds(fitness_seconds);
    s_fitness_seconds = fitness_seconds;

    bool had_fitness_data = s_fitness_update_time > 0;
    s_fitness_update_time = time(NULL);
    if(!had_fitness_data) 
      activate_fitness_mode();
    
  }

  // Handle Message: Fitness Meters
  Tuple *fitness_meters_t = dict_find(iter, MESSAGE_KEY_FITNESS_METERS);
  if(fitness_meters_t) {
    int fitness_meters = fitness_meters_t->value->int32;

    // A smaller distance means a new workout was started
    if(fitness_meters < s_fitness_meters) {
      reset_pace();
      pace_on_workout_seconds(s_fitness_seconds); // sets the start point again if we are at the workout start
    }

    // calculate pace only when we have a new distance value,
    // because distance changes in steps, but time updates every second
    if(fitness_meters > s_fitness_meters && s_fitness_seconds > 0) {
      add_pace_sample(s_fitness_seconds, fitness_meters);
    }
    s_fitness_meters = fitness_meters;

    bool had_fitness_data = s_fitness_update_time > 0;
    s_fitness_update_time = time(NULL);
    if(!had_fitness_data) 
      activate_fitness_mode();
   
  }
}

// ============================================================================
// Lifecycle
// ============================================================================
static void main_window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(root);
  int half_height = bounds.size.h / 2;

  s_graph_layer = layer_create(GRect(0, 0, bounds.size.w, half_height));
  layer_set_update_proc(s_graph_layer, graph_layer_update_proc);
  layer_add_child(root, s_graph_layer);

  s_glucose_layer = text_layer_create(GRect(0, 15, bounds.size.w - 35, 50));
  text_layer_set_background_color(s_glucose_layer, GColorClear);
  text_layer_set_font(s_glucose_layer, fonts_get_system_font(FONT_KEY_BITHAM_42_BOLD));
  text_layer_set_text_alignment(s_glucose_layer, GTextAlignmentCenter);
  text_layer_set_text_color(s_glucose_layer, GColorBlack);
  text_layer_set_text(s_glucose_layer, "...");
  layer_add_child(root, text_layer_get_layer(s_glucose_layer));

  s_trend_layer = layer_create(GRect(bounds.size.w - 50, 0, 35, half_height));
  layer_set_update_proc(s_trend_layer, trend_layer_update_proc);
  layer_add_child(root, s_trend_layer);

  s_battery_phone_layer = text_layer_create(GRect(bounds.size.w - 42, 2, 40, 15));
  text_layer_set_background_color(s_battery_phone_layer, GColorClear);
  text_layer_set_font(s_battery_phone_layer, fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD));
  text_layer_set_text_alignment(s_battery_phone_layer, GTextAlignmentRight);
  text_layer_set_text_color(s_battery_phone_layer, GColorBlack);
  text_layer_set_text(s_battery_phone_layer, "");
  layer_add_child(root, text_layer_get_layer(s_battery_phone_layer));

  s_battery_watch_layer = text_layer_create(GRect(5, 2, 40, 15));
  text_layer_set_background_color(s_battery_watch_layer, GColorClear);
  text_layer_set_font(s_battery_watch_layer, fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD));
  text_layer_set_text_alignment(s_battery_watch_layer, GTextAlignmentLeft);
  text_layer_set_text_color(s_battery_watch_layer, GColorBlack);
  text_layer_set_text(s_battery_watch_layer, "");
  layer_add_child(root, text_layer_get_layer(s_battery_watch_layer));

  s_auto_mode_layer =  text_layer_create(GRect(bounds.size.w/2 - 30, 2, 60, 15));
  text_layer_set_background_color(s_auto_mode_layer, GColorClear);
  text_layer_set_font(s_auto_mode_layer, fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD));
  text_layer_set_text_alignment(s_auto_mode_layer, GTextAlignmentCenter);
  text_layer_set_text_color(s_auto_mode_layer, GColorRed);
  text_layer_set_text(s_auto_mode_layer, "");
  layer_add_child(root, text_layer_get_layer(s_auto_mode_layer));

  s_snooze_layer = text_layer_create(GRect(bounds.size.w - 50, half_height - 18, 45, 15));
  text_layer_set_background_color(s_snooze_layer, GColorClear);
  text_layer_set_font(s_snooze_layer, fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD));
  text_layer_set_text_alignment(s_snooze_layer, GTextAlignmentRight);
  text_layer_set_text_color(s_snooze_layer, GColorBlack);
  text_layer_set_text(s_snooze_layer, "");
  layer_add_child(root, text_layer_get_layer(s_snooze_layer));

  s_alert_layer = text_layer_create(GRect(5, half_height - 18, bounds.size.w, 15));
  text_layer_set_background_color(s_alert_layer, GColorClear);
  text_layer_set_font(s_alert_layer, fonts_get_system_font(FONT_KEY_GOTHIC_14_BOLD));
  text_layer_set_text_alignment(s_alert_layer, GTextAlignmentLeft);
  text_layer_set_text_color(s_alert_layer, GColorBlack);
  text_layer_set_text(s_alert_layer, "");
  layer_add_child(root, text_layer_get_layer(s_alert_layer));

  s_time_layer = text_layer_create(GRect(0, half_height + 5, bounds.size.w, 50));
  text_layer_set_background_color(s_time_layer, GColorClear);
  text_layer_set_text_color(s_time_layer, GColorWhite);
  text_layer_set_font(s_time_layer, fonts_get_system_font(FONT_KEY_BITHAM_42_BOLD));
  text_layer_set_text_alignment(s_time_layer, GTextAlignmentCenter);
  layer_add_child(root, text_layer_get_layer(s_time_layer));

  s_pace_layer = text_layer_create(GRect(0, bounds.size.h - 55, bounds.size.w, 30));
  text_layer_set_background_color(s_pace_layer, GColorClear);
  text_layer_set_text_color(s_pace_layer, GColorWhite);
  text_layer_set_font(s_pace_layer, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD));
  text_layer_set_text_alignment(s_pace_layer, GTextAlignmentCenter);
  layer_add_child(root, text_layer_get_layer(s_pace_layer));

  s_date_layer = text_layer_create(GRect(0, bounds.size.h - 32, bounds.size.w, 30));
  text_layer_set_background_color(s_date_layer, GColorClear);
  text_layer_set_text_color(s_date_layer, GColorWhite);
  text_layer_set_font(s_date_layer, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD));
  text_layer_set_text_alignment(s_date_layer, GTextAlignmentCenter);
  layer_add_child(root, text_layer_get_layer(s_date_layer));
}

static void main_window_unload(Window *window) {
  text_layer_destroy(s_time_layer); text_layer_destroy(s_date_layer); text_layer_destroy(s_glucose_layer); text_layer_destroy(s_battery_watch_layer); text_layer_destroy(s_battery_phone_layer); text_layer_destroy(s_alert_layer); text_layer_destroy(s_auto_mode_layer); text_layer_destroy(s_snooze_layer); text_layer_destroy(s_pace_layer);
  layer_destroy(s_trend_layer); layer_destroy(s_graph_layer);
}

static void init() {
  s_main_window = window_create();
  window_set_background_color(s_main_window, GColorBlack);
  window_set_window_handlers(s_main_window, (WindowHandlers) { .load = main_window_load, .unload = main_window_unload });
  window_stack_push(s_main_window, false);

  // Restore data 
  if (persist_exists(PERSIST_KEY_UPDATE_TIME)) {
    s_update_time = persist_read_int(PERSIST_KEY_UPDATE_TIME);
  }
  if (persist_exists(PERSIST_KEY_HISTORY)) {
    persist_read_data(PERSIST_KEY_HISTORY, s_history, sizeof(s_history));
    s_has_history = true;
    
  }
  if (persist_exists(PERSIST_KEY_GLUCOSE_RAW)) {
    s_glucose = persist_read_int(PERSIST_KEY_GLUCOSE_RAW);
  }
  if (persist_exists(PERSIST_KEY_TREND)) {
    s_trend = (GlucoseTrend)persist_read_int(PERSIST_KEY_TREND);
  }
  if (persist_exists(PERSIST_KEY_ALERT_TYPE)) {
    s_alert_type = (AlertType)persist_read_int(PERSIST_KEY_ALERT_TYPE);

    if(s_alert_type != ALERT_NO_ALERT) {
      s_alert_timer = app_timer_register(1000, alert_handler, NULL);
    }
  }
  if (persist_exists(PERSIST_KEY_WATCH_BATTERY)) {
    s_watch_battery = persist_read_int(PERSIST_KEY_WATCH_BATTERY);
  }
  if (persist_exists(PERSIST_KEY_PHONE_BATTERY)) {
    s_phone_battery = persist_read_int(PERSIST_KEY_PHONE_BATTERY);
  }
  if (persist_exists(PERSIST_KEY_AUTO_MODE_STATUS)) {
    s_auto_mode = persist_read_int(PERSIST_KEY_AUTO_MODE_STATUS) == 1;
  }
  if (persist_exists(PERSIST_KEY_SNOOZE_TIME)) {
    s_snooze_time = (time_t)persist_read_int(PERSIST_KEY_SNOOZE_TIME);
  }

  // Update UI with restored values
  update_glucose_ui();
  update_battery_ui();
  update_auto_mode_ui();
  update_snooze_timer_ui();
  update_alert_label_ui();
  layer_mark_dirty(s_graph_layer);
  layer_mark_dirty(s_trend_layer);

  //check freshness of glucose value and trigger no connect alert if necessary
  if (s_update_time > 0) {
    int32_t timer_time = get_missing_glucose_timeout();
    time_t now = time(NULL);
    if (now - s_update_time > timer_time / 1000) {
      if(now - s_update_time > (timer_time + NO_CONNECT_ESCALATION_TIME) / 1000) { // If even the escalate time has passed, directly escalate to no connect alert
        no_connect_timer_escalate_callback(NULL);
      } else {
        missing_glucose_timer_callback(NULL); 
      }
    } else {
      s_missing_glucose_timer = app_timer_register((timer_time - (now - s_update_time) * 1000), missing_glucose_timer_callback, NULL);
    } 
  }

  update_time_and_fitness_ui();
  tick_timer_service_subscribe(MINUTE_UNIT, (TickHandler)update_time_and_fitness_ui);
  battery_state_service_subscribe(battery_callback);
  battery_callback(battery_state_service_peek());
  accel_tap_service_subscribe(tap_handler);

  app_message_register_inbox_received(inbox_received_callback);
  app_message_open(256, 256);

  // Request initial data, they are sent when newer as 5 minutes old
  DictionaryIterator *iter;
  if (app_message_outbox_begin(&iter) == APP_MSG_OK) {
    dict_write_int8(iter, MESSAGE_KEY_AWAIT_VALUES, 1);
    app_message_outbox_send();
  }
}

static void deinit() {
  if (s_missing_glucose_timer) app_timer_cancel(s_missing_glucose_timer);
  if (s_missing_glucose_timer_escalate) app_timer_cancel(s_missing_glucose_timer_escalate);
  if (s_alert_timer) app_timer_cancel(s_alert_timer);
  if (s_no_value_alert_timer) app_timer_cancel(s_no_value_alert_timer);

  persist_write_int(PERSIST_KEY_UPDATE_TIME, (int)s_update_time);
  persist_write_data(PERSIST_KEY_HISTORY, s_history, sizeof(s_history));
  persist_write_string(PERSIST_KEY_GLUCOSE, s_glucose_buffer);
  persist_write_int(PERSIST_KEY_GLUCOSE_RAW, s_glucose);
  persist_write_int(PERSIST_KEY_TREND, (int)s_trend);
  persist_write_int(PERSIST_KEY_ALERT_TYPE, (int)s_alert_type);
  persist_write_int(PERSIST_KEY_SNOOZE_TIME, (int)s_snooze_time);
  persist_write_int(PERSIST_KEY_WATCH_BATTERY, s_watch_battery);
  persist_write_int(PERSIST_KEY_PHONE_BATTERY, s_phone_battery);
  persist_write_int(PERSIST_KEY_AUTO_MODE_STATUS, s_auto_mode ? 1 : 0);


  accel_tap_service_unsubscribe();
  battery_state_service_unsubscribe();
  tick_timer_service_unsubscribe();

  window_destroy(s_main_window);
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}
