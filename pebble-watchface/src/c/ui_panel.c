#include "ui_panel.h"

#define STATUS_HEIGHT 17
#define STATUS_OFFSET 3 // status row content a bit lower, away from the bezel
#define GRAPH_BELOW_TOP 62 // top of the graph when it is shown below the value

// Same values as GlucoseTrend in diaface.c
enum { T_DOUBLE_UP, T_SINGLE_UP, T_45_UP, T_FLAT, T_45_DOWN, T_SINGLE_DOWN, T_DOUBLE_DOWN };

static bool is_low_alert(int alert) {
  return alert == PANEL_ALERT_HYPO_MILD || alert == PANEL_ALERT_HYPO_STRONG || alert == PANEL_ALERT_FALLING_URGENT;
}

// Color of the alert box
static GColor alert_color(int alert) {
  if (is_low_alert(alert)) return GColorRed;
  if (alert == PANEL_ALERT_HYPER) return GColorOrange;
  return GColorLightGray; // no connect, no value (light, so it stands out on a dark background)
}

static void draw_text(GContext *ctx, const char *text, const char *font_key, GRect rect, GTextAlignment align, GColor color) {
  graphics_context_set_text_color(ctx, color);
  graphics_draw_text(ctx, text, fonts_get_system_font(font_key), rect, GTextOverflowModeTrailingEllipsis, align, NULL);
}

// ---------------------------------------------------------------------------
// Status row
// ---------------------------------------------------------------------------
static void draw_watch_icon(GContext *ctx, GPoint p, GColor color) {
  graphics_context_set_stroke_color(ctx, color);
  graphics_context_set_fill_color(ctx, color);
  graphics_fill_rect(ctx, GRect(p.x + 2, p.y, 5, 2), 0, GCornerNone);       // strap
  graphics_draw_round_rect(ctx, GRect(p.x, p.y + 2, 9, 9), 2);              // case
  graphics_fill_rect(ctx, GRect(p.x + 2, p.y + 11, 5, 2), 0, GCornerNone);  // strap
}

static void draw_phone_icon(GContext *ctx, GPoint p, GColor color) {
  graphics_context_set_stroke_color(ctx, color);
  graphics_context_set_fill_color(ctx, color);
  graphics_draw_round_rect(ctx, GRect(p.x, p.y, 8, 13), 1);
  graphics_fill_rect(ctx, GRect(p.x + 3, p.y + 10, 2, 1), 0, GCornerNone);
}

static void draw_moon(GContext *ctx, GPoint c, GColor fg, GColor bg) {
  graphics_context_set_fill_color(ctx, fg);
  graphics_fill_circle(ctx, c, 6);
  graphics_context_set_fill_color(ctx, bg);
  graphics_fill_circle(ctx, GPoint(c.x + 3, c.y - 2), 5);
}

static void draw_status_row(GContext *ctx, int w, const PanelState *s, GColor bg) {
  graphics_context_set_stroke_width(ctx, 1);
  static char watch[16], phone[16], age[16];

  if (s->watch_battery >= 0) {
    GColor c = s->watch_battery <= 10 ? GColorRed : GColorBlack;
    draw_watch_icon(ctx, GPoint(2, 2 + STATUS_OFFSET), c);
    snprintf(watch, sizeof(watch), s->watch_charging ? "%d+" : "%d", s->watch_battery);
    draw_text(ctx, watch, FONT_KEY_GOTHIC_14_BOLD, GRect(13, -1 + STATUS_OFFSET, 34, 16), GTextAlignmentLeft, c);
  }

  if (s->phone_battery >= 0) {
    GColor c = s->phone_battery <= 20 ? GColorRed : GColorBlack;
    snprintf(phone, sizeof(phone), "%d", s->phone_battery);
    draw_text(ctx, phone, FONT_KEY_GOTHIC_14_BOLD, GRect(w - 48, -1 + STATUS_OFFSET, 34, 16), GTextAlignmentRight, c);
    draw_phone_icon(ctx, GPoint(w - 10, 1 + STATUS_OFFSET), c);
  }

  // Age of the value: tells at a glance whether the number can be trusted
  bool has_age = s->age_minutes >= 0 && (s->glucose > 0 || s->stale);
  GColor age_color = s->stale ? GColorRed : GColorDarkGray;
  if (s->clock) {
    // Sport view: clock in the middle, age right of it (left out while the value is fresh)
    bool show_age = has_age && (s->age_minutes >= 1 || s->stale);
    int clock_w = 40, age_w = 22;
    int x = show_age ? w / 2 - (clock_w + age_w) / 2 : w / 2 - clock_w / 2;
    draw_text(ctx, s->clock, FONT_KEY_GOTHIC_18_BOLD, GRect(x, -4 + STATUS_OFFSET, clock_w, 20), GTextAlignmentCenter, GColorBlack);
    if (show_age) {
      if (s->age_minutes < 60) snprintf(age, sizeof(age), "%d'", s->age_minutes);
      else snprintf(age, sizeof(age), "%dh", s->age_minutes / 60);
      draw_text(ctx, age, FONT_KEY_GOTHIC_14_BOLD, GRect(x + clock_w, -1 + STATUS_OFFSET, age_w, 16), GTextAlignmentLeft, age_color);
    }
    return;
  }
  if (has_age) {
    if (s->age_minutes < 1) snprintf(age, sizeof(age), "jetzt");
    else if (s->age_minutes < 60) snprintf(age, sizeof(age), "%d min", s->age_minutes);
    else snprintf(age, sizeof(age), "%d h", s->age_minutes / 60);
    draw_text(ctx, age, FONT_KEY_GOTHIC_14_BOLD, GRect(w / 2 - 25, -1 + STATUS_OFFSET, 50, 16), GTextAlignmentCenter, age_color);
  }

  if (s->night) draw_moon(ctx, GPoint(w / 2 - 34, 8 + STATUS_OFFSET), GColorBlack, bg);
}

bool ui_panel_has_alert(const PanelState *s) {
  return s->alert != PANEL_ALERT_NONE || s->auto_off;
}

// Alert box (middle of the screen): alert label (centered, or left with the snooze countdown on the right)
void ui_panel_draw_alert(GContext *ctx, GRect rect, const PanelState *s, GColor bg) {
  static char label[40], snooze[16];
  GColor color;
  if (s->alert != PANEL_ALERT_NONE) {
    color = alert_color(s->alert);
    snprintf(label, sizeof(label), "%s%s", s->alert_label, s->auto_off ? "  OFF" : "");
  } else { // only auto mode off
    color = GColorChromeYellow;
    snprintf(label, sizeof(label), "AUTO OFF");
  }
  graphics_context_set_fill_color(ctx, color);
  graphics_fill_rect(ctx, rect, 5, GCornersAll);
  if (gcolor_equal(color, bg)) {
    graphics_context_set_stroke_width(ctx, 1);
    graphics_context_set_stroke_color(ctx, gcolor_legible_over(bg));
    graphics_draw_round_rect(ctx, rect, 5);
  }

  GColor text = gcolor_legible_over(color);
  int x = rect.origin.x, y = rect.origin.y + (rect.size.h - 18) / 2 - 3, w = rect.size.w;
  bool snoozed = s->alert != PANEL_ALERT_NONE && s->snooze_minutes > 0;
  if (snoozed) {
    snprintf(snooze, sizeof(snooze), "zZ %d'", s->snooze_minutes);
    draw_text(ctx, label, FONT_KEY_GOTHIC_18_BOLD, GRect(x + 6, y, w - 56, 22), GTextAlignmentLeft, text);
    draw_text(ctx, snooze, FONT_KEY_GOTHIC_18_BOLD, GRect(x + w - 52, y, 46, 22), GTextAlignmentRight, text);
  } else {
    draw_text(ctx, label, FONT_KEY_GOTHIC_18_BOLD, GRect(x + 4, y, w - 8, 22), GTextAlignmentCenter, text);
  }
}

// ---------------------------------------------------------------------------
// Glucose value and trend
// ---------------------------------------------------------------------------
static void draw_arrow_head(GContext *ctx, GPoint end, int dx, int dy) {
  graphics_draw_line(ctx, end, GPoint(end.x - dx - dy, end.y - dy + dx));
  graphics_draw_line(ctx, end, GPoint(end.x - dx + dy, end.y - dy - dx));
}

static void draw_trend(GContext *ctx, int trend, int xc, int yc) {
  const int r = 14;
  const int d = r * 10 / 14; // diagonal
  graphics_context_set_stroke_width(ctx, 5);
  bool fast = trend == T_DOUBLE_UP || trend == T_DOUBLE_DOWN;
  graphics_context_set_stroke_color(ctx, fast ? GColorRed : GColorBlack);
  switch (trend) {
    case T_DOUBLE_UP:
      graphics_draw_line(ctx, GPoint(xc - 4, yc + r), GPoint(xc - 4, yc - r)); draw_arrow_head(ctx, GPoint(xc - 4, yc - r), 0, -5);
      graphics_draw_line(ctx, GPoint(xc + 4, yc + r), GPoint(xc + 4, yc - r)); draw_arrow_head(ctx, GPoint(xc + 4, yc - r), 0, -5);
      break;
    case T_SINGLE_UP:
      graphics_draw_line(ctx, GPoint(xc, yc + r), GPoint(xc, yc - r)); draw_arrow_head(ctx, GPoint(xc, yc - r), 0, -5);
      break;
    case T_45_UP:
      graphics_draw_line(ctx, GPoint(xc - d, yc + d), GPoint(xc + d, yc - d)); draw_arrow_head(ctx, GPoint(xc + d, yc - d), 4, -4);
      break;
    case T_FLAT:
      graphics_draw_line(ctx, GPoint(xc - r, yc), GPoint(xc + r, yc)); draw_arrow_head(ctx, GPoint(xc + r, yc), 6, 0);
      break;
    case T_45_DOWN:
      graphics_draw_line(ctx, GPoint(xc - d, yc - d), GPoint(xc + d, yc + d)); draw_arrow_head(ctx, GPoint(xc + d, yc + d), 4, 4);
      break;
    case T_SINGLE_DOWN:
      graphics_draw_line(ctx, GPoint(xc, yc - r), GPoint(xc, yc + r)); draw_arrow_head(ctx, GPoint(xc, yc + r), 0, 5);
      break;
    case T_DOUBLE_DOWN:
      graphics_draw_line(ctx, GPoint(xc - 4, yc - r), GPoint(xc - 4, yc + r)); draw_arrow_head(ctx, GPoint(xc - 4, yc + r), 0, 5);
      graphics_draw_line(ctx, GPoint(xc + 4, yc - r), GPoint(xc + 4, yc + r)); draw_arrow_head(ctx, GPoint(xc + 4, yc + r), 0, 5);
      break;
    default: break;
  }
}

static void draw_glucose(GContext *ctx, int w, const PanelState *s) {
  static char text[12];
  if (s->no_connect) snprintf(text, sizeof(text), "N/A");
  else if (s->glucose > 0) snprintf(text, sizeof(text), "%d.%d", s->glucose / 10, s->glucose % 10);
  else snprintf(text, sizeof(text), "---");

  GColor color = s->stale ? GColorRed : GColorBlack;
  draw_text(ctx, text, FONT_KEY_BITHAM_42_BOLD, GRect(0, STATUS_HEIGHT - 4, w - 40, 50), GTextAlignmentCenter, color);
  if (!s->no_connect && s->glucose > 0) draw_trend(ctx, s->trend, w - 22, STATUS_HEIGHT + 22);
}

// ---------------------------------------------------------------------------
// Graph
// ---------------------------------------------------------------------------
static int graph_y(int value, int lower, int upper, GRect r) {
  if (value < lower) value = lower;
  if (value > upper) value = upper;
  return r.origin.y + r.size.h - 1 - (value - lower) * (r.size.h - 1) / (upper - lower);
}

static GColor value_color(int v, const PanelState *s) {
  if (v < s->low_threshold) return GColorRed;
  if (v > s->high_threshold) return GColorOrange;
  return GColorBlue;
}

static void draw_graph(GContext *ctx, GRect r, const PanelState *s, GColor bg) {
  // Fixed lower end, so the band does not jump; upper end grows with high values
  int lower = 20, upper = 150;
  for (int i = 0; i < s->history_size; i++) if (s->history[i] > upper) upper = s->history[i];

  // Target range as a band
  int band_top = graph_y(s->high_threshold, lower, upper, r);
  int band_bottom = graph_y(s->low_threshold, lower, upper, r);
  graphics_context_set_fill_color(ctx, gcolor_equal(bg, GColorWhite) ? GColorMintGreen : GColorWhite);
  graphics_fill_rect(ctx, GRect(r.origin.x, band_top, r.size.w, band_bottom - band_top + 1), 0, GCornerNone);

  if (!s->has_history) return;

  int n = s->history_size;
  graphics_context_set_stroke_width(ctx, 2);
  int last = -1;
  for (int i = 0; i < n - 1; i++) {
    if (s->history[i] == 0 || s->history[i + 1] == 0) continue;
    graphics_context_set_stroke_color(ctx, value_color(s->history[i + 1], s));
    graphics_draw_line(ctx,
      GPoint(r.origin.x + i * (r.size.w - 4) / (n - 1), graph_y(s->history[i], lower, upper, r)),
      GPoint(r.origin.x + (i + 1) * (r.size.w - 4) / (n - 1), graph_y(s->history[i + 1], lower, upper, r)));
    last = i + 1;
  }
  // Current value as a dot at the right end
  if (last >= 0) {
    graphics_context_set_fill_color(ctx, value_color(s->history[last], s));
    graphics_fill_circle(ctx, GPoint(r.origin.x + last * (r.size.w - 4) / (n - 1), graph_y(s->history[last], lower, upper, r)), 3);
  }
}

// ---------------------------------------------------------------------------
void ui_panel_draw(GContext *ctx, GRect bounds, const PanelState *s) {
  int w = bounds.size.w, h = bounds.size.h;

  GColor bg = GColorWhite; // alerts are shown by the colored box in the middle
  graphics_context_set_fill_color(ctx, bg);
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);

  // The graph is drawn first, so the value and the status row stay on top of it
  int graph_top = s->graph_below ? GRAPH_BELOW_TOP : STATUS_HEIGHT + STATUS_OFFSET;
  int graph_height = h - graph_top - 1;
  if (graph_height >= 14) draw_graph(ctx, GRect(0, graph_top, w, graph_height), s, bg);

  draw_glucose(ctx, w, s);

  draw_status_row(ctx, w, s, bg);
}
