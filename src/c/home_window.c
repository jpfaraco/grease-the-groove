#include "windows.h"
#include "gtg_shared.h"

// Three views, Up and Down cycle through them:
//   day   - today's reps, sets, reps per exercise, next nudge, and a "Do a set now" button (Select)
//   week  - last 7 days, bars stacked by exercise, height = reps
//   month - last 6 weeks as a grid, brighter = more reps (like GitHub's contribution graph)

typedef enum { VIEW_DAY, VIEW_WEEK, VIEW_MONTH, VIEW_COUNT } View;

#define SLIDE_MS 180

static Window *s_window;
static Layer *s_views[VIEW_COUNT];
static Layer *s_overlay;
static View s_view;
static Animation *s_anim;

static const char *const WEEKDAY_LETTERS[] = {"S", "M", "T", "W", "T", "F", "S"};

static GColor prv_ex_color(int e) {
#ifdef PBL_COLOR
  static const uint8_t argb[GTG_EXERCISE_COUNT] = {
      GColorChromeYellowARGB8, GColorVividCeruleanARGB8, GColorFashionMagentaARGB8,
      GColorMalachiteARGB8, GColorWhiteARGB8};
  return (GColor){.argb = argb[e]};
#else
  return GColorWhite;
#endif
}

static GColor prv_accent(void) {
  return PBL_IF_COLOR_ELSE(GColorChromeYellow, GColorWhite);
}

static void prv_text(GContext *ctx, const char *text, const char *font, GRect box,
                     GTextAlignment align, GColor color) {
  graphics_context_set_text_color(ctx, color);
  graphics_draw_text(ctx, text, fonts_get_system_font(font), box, GTextOverflowModeTrailingEllipsis,
                     align, NULL);
}

static void prv_triangle(GContext *ctx, GPoint c, bool up) {
  int16_t d = up ? -1 : 1;
  GPoint pts[3] = {GPoint(c.x, c.y + d * 4), GPoint(c.x - 5, c.y - d * 3),
                   GPoint(c.x + 5, c.y - d * 3)};
  GPathInfo info = {.num_points = 3, .points = pts};
  GPath *path = gpath_create(&info);
  graphics_context_set_fill_color(ctx, GColorDarkGray);
  gpath_draw_filled(ctx, path);
  gpath_destroy(path);
}

static void prv_page_dots(GContext *ctx, GRect b) {
  for (int i = 0; i < VIEW_COUNT; i++) {
    graphics_context_set_fill_color(ctx, i == (int)s_view ? GColorWhite : GColorDarkGray);
    graphics_fill_circle(ctx, GPoint(5, b.size.h / 2 - 10 + i * 10), 2);
  }
  prv_triangle(ctx, GPoint(b.size.w - 10, 10), true);
  prv_triangle(ctx, GPoint(b.size.w - 10, b.size.h - 10), false);
}

static int prv_today_wday(void) {
  time_t now = time(NULL);
  return localtime(&now)->tm_wday;
}

static void prv_draw_day(GContext *ctx, GRect b) {
  int16_t w = b.size.w;
  static char reps_buf[8], sets_buf[32], line[32], next_buf[40];
  int16_t today[GTG_EXERCISE_COUNT];
  gtg_read_array(GTG_KEY_TODAY_EX, today, GTG_EXERCISE_COUNT);
  int total = 0;
  for (int i = 0; i < GTG_EXERCISE_COUNT; i++) {
    total += today[i];
  }
  int sets = (int)gtg_read(GTG_KEY_DONE_TODAY, 0);

  prv_text(ctx, "Today", FONT_KEY_GOTHIC_18, GRect(0, 0, w, 22), GTextAlignmentCenter, GColorLightGray);
  snprintf(reps_buf, sizeof(reps_buf), "%d", total);
  prv_text(ctx, reps_buf, FONT_KEY_LECO_42_NUMBERS, GRect(0, 18, w, 48), GTextAlignmentCenter,
           GColorWhite);
  snprintf(sets_buf, sizeof(sets_buf), "reps · %d set%s", sets, sets == 1 ? "" : "s");
  prv_text(ctx, sets_buf, FONT_KEY_GOTHIC_18, GRect(0, 64, w, 22), GTextAlignmentCenter, GColorWhite);

  // Do a set now, next to the Select button.
  GRect btn = GRect(24, 92, w - 48, 34);
  graphics_context_set_fill_color(ctx, prv_accent());
  graphics_fill_rect(ctx, btn, 17, GCornersAll);
  prv_text(ctx, "Do a set now", FONT_KEY_GOTHIC_24_BOLD, GRect(btn.origin.x, btn.origin.y + 1, btn.size.w, 30),
           GTextAlignmentCenter, GColorBlack);

  // Reps per exercise: one centered column for up to three, two columns for more.
  int items[GTG_EXERCISE_COUNT];
  int n = 0;
  for (int i = 0; i < GTG_EXERCISE_COUNT; i++) {
    if (today[i]) {
      items[n++] = i;
    }
  }
  if (!n) {
    prv_text(ctx, "No sets yet today", FONT_KEY_GOTHIC_18, GRect(0, 134, w, 22), GTextAlignmentCenter,
             GColorDarkGray);
  }
  for (int k = 0; k < n; k++) {
    int i = items[k];
    int16_t x, y;
    const char *font;
    if (n <= 3) {
      x = btn.origin.x;
      y = 134 + k * 20;
      font = FONT_KEY_GOTHIC_18;
    } else {
      x = btn.origin.x + (k % 2) * (btn.size.w / 2 + 4);
      y = 136 + (k / 2) * 18;
      font = FONT_KEY_GOTHIC_14;
    }
    graphics_context_set_fill_color(ctx, prv_ex_color(i));
    graphics_fill_circle(ctx, GPoint(x + 3, y + (n <= 3 ? 11 : 9)), 3);
    snprintf(line, sizeof(line), n <= 3 ? "%s  %d" : "%s %d", GTG_EXERCISES[i], today[i]);
    prv_text(ctx, line, font, GRect(x + 10, y, (n <= 3 ? btn.size.w - 10 : btn.size.w / 2 - 10), 22),
             GTextAlignmentLeft, GColorWhite);
  }

  if (gtg_read(GTG_KEY_PAUSED, 0)) {
    snprintf(next_buf, sizeof(next_buf), "Nudges paused");
  } else {
    int e = gtg_next_exercise();
    int32_t reps = gtg_reps(e);
    if (reps) {
      snprintf(next_buf, sizeof(next_buf), "Next nudge: %d %s", (int)reps, GTG_EXERCISES[e]);
    } else {
      snprintf(next_buf, sizeof(next_buf), "Next nudge: %s test", GTG_EXERCISES[e]);
    }
  }
  prv_text(ctx, next_buf, FONT_KEY_GOTHIC_14, GRect(0, b.size.h - 32, w, 18), GTextAlignmentCenter,
           GColorLightGray);
}

static void prv_draw_week(GContext *ctx, GRect b) {
  int16_t w = b.size.w, h = b.size.h;
  static int16_t hist[GTG_HISTORY_DAYS * GTG_EXERCISE_COUNT];
  int16_t today[GTG_EXERCISE_COUNT];
  gtg_read_array(GTG_KEY_WEEK_EX, hist, GTG_HISTORY_DAYS * GTG_EXERCISE_COUNT);
  gtg_read_array(GTG_KEY_TODAY_EX, today, GTG_EXERCISE_COUNT);

  // Column c = 0..6, left to right: six days ago ... today.
  int16_t vals[GTG_HISTORY_DAYS][GTG_EXERCISE_COUNT];
  int week_total = 0, top = 1;
  int used = 0;
  for (int c = 0; c < GTG_HISTORY_DAYS; c++) {
    int days_ago = GTG_HISTORY_DAYS - 1 - c;
    int sum = 0;
    for (int e = 0; e < GTG_EXERCISE_COUNT; e++) {
      vals[c][e] = days_ago == 0 ? today[e] : hist[(days_ago - 1) * GTG_EXERCISE_COUNT + e];
      sum += vals[c][e];
      if (vals[c][e]) {
        used |= 1 << e;
      }
    }
    week_total += sum;
    if (sum > top) {
      top = sum;
    }
  }

  static char title[32];
  snprintf(title, sizeof(title), "Last 7 days · %d reps", week_total);
  prv_text(ctx, title, FONT_KEY_GOTHIC_18_BOLD, GRect(0, 0, w, 22), GTextAlignmentCenter, GColorWhite);

  int16_t col_w = (w - 36) / GTG_HISTORY_DAYS;
  int16_t chart_w = col_w * GTG_HISTORY_DAYS;
  GRect area = GRect((w - chart_w) / 2, 28, chart_w, h - 28 - 84);
  int16_t bar_w = col_w - 6;
  int wday = prv_today_wday();
  for (int c = 0; c < GTG_HISTORY_DAYS; c++) {
    int16_t x = area.origin.x + c * col_w + 3;
    int16_t base = area.origin.y + area.size.h;
    bool empty = true;
    for (int e = 0; e < GTG_EXERCISE_COUNT; e++) {
      if (!vals[c][e]) {
        continue;
      }
      empty = false;
      int16_t seg = (int16_t)(vals[c][e] * area.size.h / top);
      if (seg < 1) {
        seg = 1;
      }
      graphics_context_set_fill_color(ctx, prv_ex_color(e));
      graphics_fill_rect(ctx, GRect(x, base - seg, bar_w, seg), 0, GCornerNone);
      base -= seg;
    }
    if (empty) {
      graphics_context_set_fill_color(ctx, GColorDarkGray);
      graphics_fill_rect(ctx, GRect(x, base - 2, bar_w, 2), 0, GCornerNone);
    }
    int d = (wday - (GTG_HISTORY_DAYS - 1 - c) + 14) % 7;
    prv_text(ctx, WEEKDAY_LETTERS[d], FONT_KEY_GOTHIC_14,
             GRect(area.origin.x + c * col_w, area.origin.y + area.size.h, col_w, 16),
             GTextAlignmentCenter, c == GTG_HISTORY_DAYS - 1 ? GColorWhite : GColorLightGray);
  }

  // Legend in two columns aligned with the chart: the exercises that appear, or the ones in the
  // rotation when the week is empty. Five fit in three rows.
  int legend = used ? used : gtg_enabled();
  int slot = 0;
  for (int e = 0; e < GTG_EXERCISE_COUNT; e++) {
    if (!(legend & (1 << e))) {
      continue;
    }
    // Align with the bars' left edges: first bar for column 1, fifth bar for column 2.
    int16_t lx = area.origin.x + 3 + (slot % 2) * (4 * col_w);
    int16_t ly = area.origin.y + area.size.h + 18 + (slot / 2) * 16;
    graphics_context_set_fill_color(ctx, prv_ex_color(e));
    graphics_fill_rect(ctx, GRect(lx, ly + 5, 8, 8), 1, GCornersAll);
    prv_text(ctx, GTG_EXERCISES[e], FONT_KEY_GOTHIC_14, GRect(lx + 11, ly, 3 * col_w, 18),
             GTextAlignmentLeft, GColorLightGray);
    slot++;
  }
}

static GColor prv_level_color(int level) {
#ifdef PBL_COLOR
  // Grayscale: black for no reps, white for the most.
  switch (level) {
    case 0: return GColorBlack;
    case 1: return GColorDarkGray;
    case 2: return GColorLightGray;
    default: return GColorWhite;
  }
#else
  return level ? GColorWhite : GColorDarkGray;
#endif
}

static void prv_draw_month(GContext *ctx, GRect b) {
  int16_t w = b.size.w, h = b.size.h;
  static int16_t days[GTG_MONTH_DAYS];
  int16_t today[GTG_EXERCISE_COUNT];
  gtg_read_array(GTG_KEY_MONTH_TOTAL, days, GTG_MONTH_DAYS);
  gtg_read_array(GTG_KEY_TODAY_EX, today, GTG_EXERCISE_COUNT);
  int today_total = 0;
  for (int e = 0; e < GTG_EXERCISE_COUNT; e++) {
    today_total += today[e];
  }

  // value(days_ago): 0 = today
  int top = today_total, sum = today_total, active = today_total ? 1 : 0;
  for (int i = 0; i < GTG_MONTH_DAYS - 1; i++) {
    if (days[i] > top) {
      top = days[i];
    }
    sum += days[i];
    active += days[i] ? 1 : 0;
  }

  static char title[32];
  snprintf(title, sizeof(title), "Last 6 weeks · %d reps", sum);
  prv_text(ctx, title, FONT_KEY_GOTHIC_18_BOLD, GRect(0, 0, w, 22), GTextAlignmentCenter, GColorWhite);

  // Rows Monday..Sunday, columns are weeks, the last column is this week.
  int mon_index = (prv_today_wday() + 6) % 7;
  int16_t cell = 20, gap = 4;
  int16_t grid_w = 6 * cell + 5 * gap;
  int16_t ox = (w - grid_w) / 2 + 6, oy = 32;
  static const char *const ROW_LABELS[] = {"M", "T", "W", "T", "F", "S", "S"};
  for (int r = 0; r < 7; r++) {
    prv_text(ctx, ROW_LABELS[r], FONT_KEY_GOTHIC_14, GRect(ox - 16, oy + r * (cell + gap) + 1, 12, 16),
             GTextAlignmentRight, GColorLightGray);
    for (int c = 0; c < 6; c++) {
      int days_ago = (5 - c) * 7 + (mon_index - r);
      if (days_ago < 0 || days_ago >= GTG_MONTH_DAYS) {
        continue;
      }
      int v = days_ago == 0 ? today_total : days[days_ago - 1];
      int level = v == 0 ? 0 : (v * 3 + top - 1) / top;
      GRect rc = GRect(ox + c * (cell + gap), oy + r * (cell + gap), cell, cell);
      graphics_context_set_fill_color(ctx, prv_level_color(level));
      graphics_fill_rect(ctx, rc, 3, GCornersAll);
      if (level == 0) {
        graphics_context_set_stroke_color(ctx, GColorDarkGray);
        graphics_context_set_stroke_width(ctx, 1);
        graphics_draw_round_rect(ctx, rc, 3);
      }
      if (days_ago == 0) {
        graphics_context_set_stroke_color(ctx, PBL_IF_COLOR_ELSE(GColorChromeYellow, GColorWhite));
        graphics_context_set_stroke_width(ctx, 1);
        graphics_draw_round_rect(ctx, grect_inset(rc, GEdgeInsets(-2)), 4);
      }
    }
  }

  static char foot[32];
  snprintf(foot, sizeof(foot), "%d active day%s", active, active == 1 ? "" : "s");
  prv_text(ctx, foot, FONT_KEY_GOTHIC_14, GRect(0, h - 30, w, 18), GTextAlignmentCenter,
           GColorLightGray);
}

static void prv_roll(void) {
  time_t now = time(NULL);
  gtg_roll_day(now);
  gtg_roll_week(now);
}

static void prv_update_day(Layer *layer, GContext *ctx) {
  prv_roll();
  prv_draw_day(ctx, layer_get_bounds(layer));
}

static void prv_update_week(Layer *layer, GContext *ctx) {
  prv_draw_week(ctx, layer_get_bounds(layer));
}

static void prv_update_month(Layer *layer, GContext *ctx) {
  prv_draw_month(ctx, layer_get_bounds(layer));
}

static void prv_update_overlay(Layer *layer, GContext *ctx) {
  prv_page_dots(ctx, layer_get_bounds(layer));
}

static void prv_refresh_all(void) {
  for (int i = 0; i < VIEW_COUNT; i++) {
    layer_mark_dirty(s_views[i]);
  }
  layer_mark_dirty(s_overlay);
}

// Slides the current view out and the next one in, like the Pebble launcher. Down moves to the
// next view (content goes up), Up to the previous one.
static void prv_go(View next, bool down) {
  if (next == s_view) {
    return;
  }
  if (s_anim) {
    animation_unschedule(s_anim);
    s_anim = NULL;
  }
  GRect full = layer_get_bounds(window_get_root_layer(s_window));
  int16_t h = full.size.h;
  for (int i = 0; i < VIEW_COUNT; i++) {
    if (i != (int)s_view && i != (int)next) {
      layer_set_hidden(s_views[i], true);
    }
  }
  Layer *out = s_views[s_view];
  Layer *in = s_views[next];
  GRect out_to = GRect(0, down ? -h : h, full.size.w, h);
  GRect in_from = GRect(0, down ? h : -h, full.size.w, h);
  layer_set_frame(in, in_from);
  layer_set_hidden(in, false);
  layer_set_hidden(out, false);

  PropertyAnimation *a = property_animation_create_layer_frame(out, NULL, &out_to);
  PropertyAnimation *b = property_animation_create_layer_frame(in, NULL, &full);
  Animation *aa = property_animation_get_animation(a);
  Animation *ab = property_animation_get_animation(b);
  animation_set_duration(aa, SLIDE_MS);
  animation_set_duration(ab, SLIDE_MS);
  animation_set_curve(aa, AnimationCurveEaseOut);
  animation_set_curve(ab, AnimationCurveEaseOut);
  s_anim = animation_spawn_create(aa, ab, NULL);
  animation_schedule(s_anim);
  s_view = next;
  layer_mark_dirty(s_overlay);
}

static void prv_select(ClickRecognizerRef recognizer, void *context) {
  if (s_view == VIEW_DAY) {
    choose_window_push();
  }
}

static void prv_up(ClickRecognizerRef recognizer, void *context) {
  prv_go((View)((s_view + VIEW_COUNT - 1) % VIEW_COUNT), false);
}

static void prv_down(ClickRecognizerRef recognizer, void *context) {
  prv_go((View)((s_view + 1) % VIEW_COUNT), true);
}

static void prv_click_config(void *context) {
  window_single_click_subscribe(BUTTON_ID_SELECT, prv_select);
  window_single_click_subscribe(BUTTON_ID_UP, prv_up);
  window_single_click_subscribe(BUTTON_ID_DOWN, prv_down);
}

static void prv_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  GRect full = layer_get_bounds(root);
  LayerUpdateProc procs[VIEW_COUNT] = {prv_update_day, prv_update_week, prv_update_month};
  for (int i = 0; i < VIEW_COUNT; i++) {
    s_views[i] = layer_create(full);
    layer_set_update_proc(s_views[i], procs[i]);
    layer_set_hidden(s_views[i], i != (int)s_view);
    layer_add_child(root, s_views[i]);
  }
  s_overlay = layer_create(full);
  layer_set_update_proc(s_overlay, prv_update_overlay);
  layer_add_child(root, s_overlay);
}

static void prv_appear(Window *window) {
  prv_refresh_all();
}

static void prv_unload(Window *window) {
  if (s_anim) {
    animation_unschedule(s_anim);
    s_anim = NULL;
  }
  for (int i = 0; i < VIEW_COUNT; i++) {
    layer_destroy(s_views[i]);
  }
  layer_destroy(s_overlay);
  window_destroy(s_window);
  s_window = NULL;
}

void home_window_refresh(void) {
  if (s_window) {
    prv_refresh_all();
  }
}

void home_window_push(void) {
  s_view = VIEW_DAY;
  s_window = window_create();
  window_set_background_color(s_window, GColorBlack);
  window_set_click_config_provider(s_window, prv_click_config);
  window_set_window_handlers(s_window, (WindowHandlers){
      .load = prv_load,
      .appear = prv_appear,
      .unload = prv_unload,
  });
  window_stack_push(s_window, true);
}

#ifdef GTG_DEV
Window *home_window_get(void) {
  return s_window;
}

// Store tour: jump to a view without the slide.
void home_window_set_view(int view) {
  if (!s_window) {
    return;
  }
  GRect full = layer_get_bounds(window_get_root_layer(s_window));
  s_view = (View)view;
  for (int i = 0; i < VIEW_COUNT; i++) {
    layer_set_frame(s_views[i], full);
    layer_set_hidden(s_views[i], i != view);
  }
  prv_refresh_all();
}
#endif
