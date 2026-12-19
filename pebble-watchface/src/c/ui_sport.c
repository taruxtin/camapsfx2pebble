#include "ui_sport.h"

static TextLayer *s_main_layer;  // pace (or elapsed time before the first distance)
static TextLayer *s_unit_layer;  // "min/km"
static TextLayer *s_info_layer;  // "4.20 km  25:03"

static char s_main_text[16], s_info_text[32];
static bool s_visible, s_alert;

static TextLayer *create_text_layer(Layer *root, GRect frame, const char *font_key) {
  TextLayer *layer = text_layer_create(frame);
  text_layer_set_background_color(layer, GColorClear);
  text_layer_set_text_color(layer, GColorWhite);
  text_layer_set_font(layer, fonts_get_system_font(font_key));
  text_layer_set_text_alignment(layer, GTextAlignmentCenter);
  text_layer_set_text(layer, "");
  layer_set_hidden(text_layer_get_layer(layer), true);
  layer_add_child(root, text_layer_get_layer(layer));
  return layer;
}

void ui_sport_create(Layer *root, int top_height) {
  GRect bounds = layer_get_bounds(root);
  int w = bounds.size.w;
  s_main_layer = create_text_layer(root, GRect(0, top_height + 6, w, 46), FONT_KEY_LECO_42_NUMBERS);
  s_unit_layer = create_text_layer(root, GRect(0, top_height + 50, w, 18), FONT_KEY_GOTHIC_14_BOLD);
  s_info_layer = create_text_layer(root, GRect(0, bounds.size.h - 30, w, 30), FONT_KEY_GOTHIC_24_BOLD);
}

void ui_sport_destroy(void) {
  text_layer_destroy(s_main_layer);
  text_layer_destroy(s_unit_layer);
  text_layer_destroy(s_info_layer);
}

void ui_sport_set_visible(bool visible) {
  s_visible = visible;
  layer_set_hidden(text_layer_get_layer(s_main_layer), !visible);
  layer_set_hidden(text_layer_get_layer(s_unit_layer), !visible || s_alert);
  layer_set_hidden(text_layer_get_layer(s_info_layer), !visible);
}

void ui_sport_set_background(GColor background) {
  GColor text_color = gcolor_legible_over(background);
  text_layer_set_text_color(s_main_layer, text_color);
  text_layer_set_text_color(s_unit_layer, text_color);
  text_layer_set_text_color(s_info_layer, text_color);
}

// Elapsed time: m:ss below one hour, h:mm from one hour on (seconds dropped so the info line fits)
static void format_duration(char *buf, size_t size, int seconds) {
  int hours = seconds / 3600, minutes = (seconds % 3600) / 60;
  if (hours > 0) snprintf(buf, size, "%d:%02d", hours, minutes);
  else snprintf(buf, size, "%d:%02d", minutes, seconds % 60);
}

void ui_sport_update(int seconds, int meters, int pace) {
  char duration[12];
  format_duration(duration, sizeof(duration), seconds);

  if (seconds > 0 && meters > 0) {
    if (pace > 0) snprintf(s_main_text, sizeof(s_main_text), "%d:%02d", pace / 60, pace % 60);
    else snprintf(s_main_text, sizeof(s_main_text), "--:--");
    text_layer_set_text(s_main_layer, s_main_text);
    text_layer_set_text(s_unit_layer, "min/km");
    snprintf(s_info_text, sizeof(s_info_text), "%d.%02d km  %s", meters / 1000, (meters % 1000) / 10, duration);
    text_layer_set_text(s_info_layer, s_info_text);
  } else {
    // No distance yet: elapsed time as main value
    snprintf(s_main_text, sizeof(s_main_text), "%s", seconds > 0 ? duration : "");
    text_layer_set_text(s_main_layer, s_main_text);
    text_layer_set_text(s_unit_layer, "");
    text_layer_set_text(s_info_layer, "");
  }
}

void ui_sport_set_alert(bool alert) {
  s_alert = alert;
  layer_set_hidden(text_layer_get_layer(s_unit_layer), !s_visible || s_alert);
}
