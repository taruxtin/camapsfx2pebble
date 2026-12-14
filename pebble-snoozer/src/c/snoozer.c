#include <pebble.h>

static Window *s_main_window;
static TextLayer *s_time_layer, *s_date_layer, *s_graph_substitute;

#define MAX_OPEN_MS 1500 // close even without an answer from the phone, so the watchface sees a short absence (= snooze)

static void finish(DictionaryIterator *iter, void *ctx) { window_stack_pop_all(false); }
static void timeout(void *ctx) { window_stack_pop_all(false); }
static void fail(DictionaryIterator *iter, AppMessageResult r, void *ctx) { window_stack_pop_all(false); }

/*
 Draw a screen wich mimics the diaface watchface but with a "SNOOZE" text instead
*/
static void main_window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(root);
  int half = bounds.size.h / 2;

  s_graph_substitute = text_layer_create(GRect(0, 0, bounds.size.w, half));
  text_layer_set_background_color(s_graph_substitute, GColorWhite);
  layer_add_child(root, text_layer_get_layer(s_graph_substitute));

  s_time_layer = text_layer_create(GRect(0, half + 5, bounds.size.w, 50));
  text_layer_set_background_color(s_time_layer, GColorClear);
  text_layer_set_text_color(s_time_layer, GColorWhite);
  text_layer_set_font(s_time_layer, fonts_get_system_font(FONT_KEY_BITHAM_30_BLACK));
  text_layer_set_text_alignment(s_time_layer, GTextAlignmentCenter);
  text_layer_set_text(s_time_layer, "SNOOZE");
  layer_add_child(root, text_layer_get_layer(s_time_layer));

  s_date_layer = text_layer_create(GRect(0, bounds.size.h - 35, bounds.size.w, 30));
  text_layer_set_background_color(s_date_layer, GColorClear);
  text_layer_set_text_color(s_date_layer, GColorWhite);
  text_layer_set_font(s_date_layer, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD));
  text_layer_set_text_alignment(s_date_layer, GTextAlignmentCenter);
  text_layer_set_text(s_date_layer, "SEND...");
  layer_add_child(root, text_layer_get_layer(s_date_layer));
}

static void main_window_unload(Window *window) {
  text_layer_destroy(s_time_layer);
  text_layer_destroy(s_date_layer);
  text_layer_destroy(s_graph_substitute);
}

static void init() {
  s_main_window = window_create();
  window_set_background_color(s_main_window, GColorBlack);
  window_set_window_handlers(s_main_window, (WindowHandlers) { .load = main_window_load, .unload = main_window_unload });
  window_stack_push(s_main_window, false);

  app_message_register_outbox_sent(finish);
  app_message_register_outbox_failed(fail);
  app_message_open(64, 64);

  app_timer_register(MAX_OPEN_MS, timeout, NULL);

  // Send the snooze message immediately (quick launch and manual launch from the menu) and exit
  DictionaryIterator *iter;
  if (app_message_outbox_begin(&iter) == APP_MSG_OK) {
    dict_write_int8(iter, MESSAGE_KEY_SNOOZE, 1);
    app_message_outbox_send();
  } else {
    window_stack_pop_all(false);
  }
}

int main(void) {
  init();
  app_event_loop();
  window_destroy(s_main_window);
}