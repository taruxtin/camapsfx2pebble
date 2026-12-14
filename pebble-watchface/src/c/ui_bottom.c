#include "ui_bottom.h"

bool ui_bottom_active(void) {
  return DESIGN_VARIANT != 0;
}

#if DESIGN_VARIANT != 0

static const char *s_weekdays[] = { "So", "Mo", "Di", "Mi", "Do", "Fr", "Sa" };

typedef struct {
  int count;      // values in the history (gaps not counted)
  int average;    // mmol/l * 10
  int low_pct, in_pct, high_pct;
} Stats;

// Statistics over the whole history (4 h)
__attribute__((unused)) static Stats calc_stats(const BottomState *s) {
  Stats st = { 0 };
  if (!s->has_history) return st;
  int sum = 0, low = 0, high = 0;
  for (int i = 0; i < s->history_size; i++) {
    int v = s->history[i];
    if (v == 0) continue;
    st.count++;
    sum += v;
    if (v < s->low_threshold) low++;
    else if (v > s->high_threshold) high++;
  }
  if (st.count == 0) return st;
  st.average = (sum + st.count / 2) / st.count;
  st.low_pct = (low * 100 + st.count / 2) / st.count;
  st.high_pct = (high * 100 + st.count / 2) / st.count;
  st.in_pct = 100 - st.low_pct - st.high_pct;
  return st;
}

static void draw_text(GContext *ctx, const char *text, const char *font_key, GRect rect, GTextAlignment align, GColor color) {
  graphics_context_set_text_color(ctx, color);
  graphics_draw_text(ctx, text, fonts_get_system_font(font_key), rect, GTextOverflowModeTrailingEllipsis, align, NULL);
}

__attribute__((unused)) static void format_time(char *buf, size_t size, const BottomState *s) {
  strftime(buf, size, s->clock_24h ? "%H:%M" : "%I:%M", s->time);
}

__attribute__((unused)) static void format_date(char *buf, size_t size, const struct tm *t) {
  snprintf(buf, size, "%s %02d.%02d.", s_weekdays[t->tm_wday], t->tm_mday, t->tm_mon + 1);
}

// 6240 -> "6'240"
__attribute__((unused)) static void format_steps(char *buf, size_t size, int steps) {
  if (steps >= 1000) snprintf(buf, size, "%d'%03d", steps / 1000, steps % 1000);
  else snprintf(buf, size, "%d", steps);
}

__attribute__((unused)) static bool light_background(const BottomState *s) {
  return gcolor_equal(gcolor_legible_over(s->background), GColorBlack);
}

#endif

// ---------------------------------------------------------------------------
// Variant 1: Wechselzeile
// ---------------------------------------------------------------------------
#if DESIGN_VARIANT == 1
static void draw_variant(GContext *ctx, GRect b, const BottomState *s) {
  int w = b.size.w, h = b.size.h;
  GColor fg = gcolor_legible_over(s->background);
  static char time_text[8], line[32];
  format_time(time_text, sizeof(time_text), s);
  draw_text(ctx, time_text, FONT_KEY_BITHAM_42_BOLD, GRect(0, 3, w, 50), GTextAlignmentCenter, fg);

  // Items that can be shown; unknown ones are left out
  enum { I_DATE, I_AVERAGE, I_IN_RANGE, I_STEPS, I_WEEK };
  int items[5], n = 0;
  Stats st = calc_stats(s);
  items[n++] = I_DATE;
  if (st.count > 0) { items[n++] = I_AVERAGE; items[n++] = I_IN_RANGE; }
  if (s->steps >= 0) items[n++] = I_STEPS;
  items[n++] = I_WEEK;

  int pos = s->time->tm_min % n;
  GColor color = fg;
  switch (items[pos]) {
    case I_DATE: format_date(line, sizeof(line), s->time); break;
    case I_AVERAGE: snprintf(line, sizeof(line), "Mittel %d.%d (4 h)", st.average / 10, st.average % 10); break;
    case I_IN_RANGE:
      snprintf(line, sizeof(line), "%d %% im Ziel", st.in_pct);
      color = light_background(s) ? GColorIslamicGreen : GColorMediumSpringGreen;
      break;
    case I_STEPS: {
      char steps[12];
      format_steps(steps, sizeof(steps), s->steps);
      snprintf(line, sizeof(line), "%s Schritte", steps);
      break;
    }
    case I_WEEK: {
      char week[4];
      strftime(week, sizeof(week), "%V", s->time);
      snprintf(line, sizeof(line), "Woche %d", atoi(week));
      break;
    }
  }
  draw_text(ctx, line, FONT_KEY_GOTHIC_24_BOLD, GRect(0, h - 36, w, 30), GTextAlignmentCenter, color);

  // Position dots
  int gap = 8, x0 = w / 2 - (n - 1) * gap / 2;
  for (int i = 0; i < n; i++) {
    graphics_context_set_fill_color(ctx, i == pos ? fg : GColorDarkGray);
    graphics_fill_circle(ctx, GPoint(x0 + i * gap, h - 5), i == pos ? 2 : 1);
  }
}
#endif

// ---------------------------------------------------------------------------
// Variant 2: Tagesfarbe
// ---------------------------------------------------------------------------
#if DESIGN_VARIANT == 2
static GColor day_color(int hour, bool light) {
  if (hour >= 5 && hour < 10) return light ? GColorOrange : GColorChromeYellow;    // Morgen
  if (hour >= 10 && hour < 17) return light ? GColorBlue : GColorPictonBlue;        // Tag
  if (hour >= 17 && hour < 21) return light ? GColorRed : GColorRajah;              // Abend
  return light ? GColorPurple : GColorLavenderIndigo;                               // Nacht
}

static void draw_variant(GContext *ctx, GRect b, const BottomState *s) {
  int w = b.size.w, h = b.size.h;
  GColor fg = gcolor_legible_over(s->background);
  GColor accent = day_color(s->time->tm_hour, light_background(s));
  GFont font = fonts_get_system_font(FONT_KEY_BITHAM_42_BOLD);

  // "12:" in the normal color, "34" in the accent color, centered together
  static char hours[8], minutes[4], date[24];
  strftime(hours, sizeof(hours), s->clock_24h ? "%H:" : "%I:", s->time);
  strftime(minutes, sizeof(minutes), "%M", s->time);
  GRect box = GRect(0, 0, w, 50);
  int wh = graphics_text_layout_get_content_size(hours, font, box, GTextOverflowModeFill, GTextAlignmentLeft).w;
  int wm = graphics_text_layout_get_content_size(minutes, font, box, GTextOverflowModeFill, GTextAlignmentLeft).w;
  int x = (w - wh - wm) / 2;
  draw_text(ctx, hours, FONT_KEY_BITHAM_42_BOLD, GRect(x, 3, wh + 4, 50), GTextAlignmentLeft, fg);
  draw_text(ctx, minutes, FONT_KEY_BITHAM_42_BOLD, GRect(x + wh, 3, wm + 4, 50), GTextAlignmentLeft, accent);

  format_date(date, sizeof(date), s->time);
  draw_text(ctx, date, FONT_KEY_GOTHIC_24_BOLD, GRect(0, h - 38, w, 30), GTextAlignmentCenter, fg);

  // Day progress: thin line from 0 to 24 h, ticks at 6, 12 and 18 h
  int x0 = 10, x1 = w - 10, y = h - 6;
  int minute_of_day = s->time->tm_hour * 60 + s->time->tm_min;
  int xp = x0 + (x1 - x0) * minute_of_day / (24 * 60);
  graphics_context_set_fill_color(ctx, GColorDarkGray);
  graphics_fill_rect(ctx, GRect(x0, y - 1, x1 - x0, 2), 0, GCornerNone);
  for (int i = 1; i < 4; i++) graphics_fill_rect(ctx, GRect(x0 + (x1 - x0) * i / 4, y - 3, 1, 6), 0, GCornerNone);
  graphics_context_set_fill_color(ctx, accent);
  graphics_fill_rect(ctx, GRect(x0, y - 1, xp - x0, 2), 0, GCornerNone);
  graphics_fill_circle(ctx, GPoint(xp, y), 3);
}
#endif

// ---------------------------------------------------------------------------
// Variant 3: Zeit im Ziel (share of the last 4 h low / in range / high)
// ---------------------------------------------------------------------------
#if DESIGN_VARIANT == 3
static void draw_variant(GContext *ctx, GRect b, const BottomState *s) {
  int w = b.size.w, h = b.size.h;
  GColor fg = gcolor_legible_over(s->background);
  bool light = light_background(s);
  static char time_text[8], date[24], pct[12];
  format_time(time_text, sizeof(time_text), s);
  draw_text(ctx, time_text, FONT_KEY_BITHAM_42_BOLD, GRect(0, 0, w, 50), GTextAlignmentCenter, fg);

  format_date(date, sizeof(date), s->time);
  draw_text(ctx, date, FONT_KEY_GOTHIC_18_BOLD, GRect(6, 41, 68, 22), GTextAlignmentLeft, fg);

  Stats st = calc_stats(s);
  int bx = 6, by = h - 14, bw = w - 12, bh = 9;
  if (st.count == 0) {
    graphics_context_set_stroke_color(ctx, GColorDarkGray);
    graphics_draw_rect(ctx, GRect(bx, by, bw, bh));
    return;
  }
  snprintf(pct, sizeof(pct), "%d %%", st.in_pct);
  draw_text(ctx, pct, FONT_KEY_GOTHIC_18_BOLD, GRect(w - 66, 41, 60, 22), GTextAlignmentRight, fg);

  // Bar of the last 4 h: low (red), in range (green), high (orange)
  int wl = bw * st.low_pct / 100, wh = bw * st.high_pct / 100;
  graphics_context_set_fill_color(ctx, light ? GColorIslamicGreen : GColorMediumSpringGreen);
  graphics_fill_rect(ctx, GRect(bx, by, bw, bh), 2, GCornersAll);
  graphics_context_set_fill_color(ctx, GColorRed);
  if (wl > 0) graphics_fill_rect(ctx, GRect(bx, by, wl, bh), 0, GCornerNone);
  graphics_context_set_fill_color(ctx, GColorOrange);
  if (wh > 0) graphics_fill_rect(ctx, GRect(bx + bw - wh, by, wh, bh), 0, GCornerNone);

}
#endif

// ---------------------------------------------------------------------------
// Variant 4: Analog
// ---------------------------------------------------------------------------
#if DESIGN_VARIANT == 4
static GPoint hand_end(GPoint c, int angle, int length) {
  return GPoint(c.x + sin_lookup(angle) * length / TRIG_MAX_RATIO, c.y - cos_lookup(angle) * length / TRIG_MAX_RATIO);
}

static void draw_variant(GContext *ctx, GRect b, const BottomState *s) {
  int w = b.size.w, h = b.size.h;
  GColor fg = gcolor_legible_over(s->background);
  GColor accent = light_background(s) ? GColorBlue : GColorPictonBlue;
  int r = h / 2 - 8;
  GPoint c = GPoint(r + 4, h / 2);

  // Dial: ticks for every hour, longer ones at 12, 3, 6 and 9
  graphics_context_set_stroke_color(ctx, fg);
  for (int i = 0; i < 12; i++) {
    int angle = TRIG_MAX_ANGLE * i / 12;
    graphics_context_set_stroke_width(ctx, i % 3 == 0 ? 3 : 1);
    graphics_draw_line(ctx, hand_end(c, angle, r - (i % 3 == 0 ? 7 : 4)), hand_end(c, angle, r));
  }

  int minute_angle = TRIG_MAX_ANGLE * s->time->tm_min / 60;
  int hour_angle = TRIG_MAX_ANGLE * ((s->time->tm_hour % 12) * 6 + s->time->tm_min / 10) / 72;
  graphics_context_set_stroke_width(ctx, 5);
  graphics_draw_line(ctx, c, hand_end(c, hour_angle, r * 5 / 10));
  graphics_context_set_stroke_color(ctx, accent);
  graphics_context_set_stroke_width(ctx, 3);
  graphics_draw_line(ctx, c, hand_end(c, minute_angle, r - 6));
  graphics_context_set_fill_color(ctx, fg);
  graphics_fill_circle(ctx, c, 3);

  // Right column: digital time, weekday and date, steps or average
  static char time_text[8], date[16], extra[24];
  int x = c.x + r + 4, cw = w - x - 1;
  format_time(time_text, sizeof(time_text), s);
  draw_text(ctx, time_text, FONT_KEY_GOTHIC_28_BOLD, GRect(x, 0, cw, 32), GTextAlignmentCenter, fg);
  snprintf(date, sizeof(date), "%s %02d.%02d.", s_weekdays[s->time->tm_wday], s->time->tm_mday, s->time->tm_mon + 1);
  draw_text(ctx, date, FONT_KEY_GOTHIC_18_BOLD, GRect(x, 30, cw, 22), GTextAlignmentCenter, fg);
  if (s->steps >= 0) {
    format_steps(extra, sizeof(extra), s->steps);
  } else {
    Stats st = calc_stats(s);
    if (st.count > 0) snprintf(extra, sizeof(extra), "Mittel %d.%d", st.average / 10, st.average % 10);
    else extra[0] = 0;
  }
  draw_text(ctx, extra, FONT_KEY_GOTHIC_18_BOLD, GRect(x, 52, cw, 22), GTextAlignmentCenter, accent);
}
#endif

void ui_bottom_draw(GContext *ctx, GRect bounds, const BottomState *s) {
#if DESIGN_VARIANT != 0
  draw_variant(ctx, bounds, s);
#endif
}
