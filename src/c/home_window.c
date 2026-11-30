#include "windows.h"
#include "gtg_shared.h"

static Window *s_window;
static Layer *s_canvas;

static const char *const WEEKDAY_LETTERS[] = {"S", "M", "T", "W", "T", "F", "S"};

static void prv_draw_text(GContext *ctx, const char *text, const char *font, GRect box,
                          GTextAlignment align, GColor color) {
  graphics_context_set_text_color(ctx, color);
  graphics_draw_text(ctx, text, fonts_get_system_font(font), box, GTextOverflowModeTrailingEllipsis,
                     align, NULL);
}

static void prv_draw_chart(GContext *ctx, GRect area, int32_t today_sets) {
  int16_t history[GTG_HISTORY_DAYS];
  gtg_read_history(history);

  // Columns left to right: six days ago ... yesterday, today.
  int32_t values[GTG_HISTORY_DAYS];
  for (int i = 0; i < GTG_HISTORY_DAYS - 1; i++) {
    values[i] = history[GTG_HISTORY_DAYS - 2 - i];
  }
  values[GTG_HISTORY_DAYS - 1] = today_sets;

  int32_t top = 1;
  for (int i = 0; i < GTG_HISTORY_DAYS; i++) {
    if (values[i] > top) {
      top = values[i];
    }
  }

  time_t now = time(NULL);
  int today_wday = localtime(&now)->tm_wday;
  int16_t label_h = 16;
  int16_t bar_area_h = area.size.h - label_h;
  int16_t col_w = area.size.w / GTG_HISTORY_DAYS;
  int16_t bar_w = col_w - 8;

  for (int i = 0; i < GTG_HISTORY_DAYS; i++) {
    bool is_today = i == GTG_HISTORY_DAYS - 1;
    int16_t x = area.origin.x + i * col_w + (col_w - bar_w) / 2;
    int16_t h = values[i] > 0 ? (int16_t)(values[i] * bar_area_h / top) : 2;
    if (h < 2) {
      h = 2;
    }
    GColor color = is_today ? PBL_IF_COLOR_ELSE(GColorChromeYellow, GColorWhite)
                            : PBL_IF_COLOR_ELSE(GColorLightGray, GColorWhite);
    if (values[i] == 0) {
      color = PBL_IF_COLOR_ELSE(GColorDarkGray, GColorWhite);
    }
    graphics_context_set_fill_color(ctx, color);
    graphics_fill_rect(ctx, GRect(x, area.origin.y + bar_area_h - h, bar_w, h), 1, GCornersTop);

    int wday = (today_wday - (GTG_HISTORY_DAYS - 1 - i) + 7 * 2) % 7;
    prv_draw_text(ctx, WEEKDAY_LETTERS[wday], FONT_KEY_GOTHIC_14,
                  GRect(area.origin.x + i * col_w, area.origin.y + bar_area_h, col_w, label_h),
                  GTextAlignmentCenter, is_today ? GColorWhite : GColorLightGray);
  }
}

static void prv_update(Layer *layer, GContext *ctx) {
  GRect b = layer_get_bounds(layer);
  int16_t w = b.size.w;
  int16_t h = b.size.h;
  static char sets_buf[8];
  static char detail_buf[40];
  static char status_buf[48];
  static char week_buf[40];

  time_t now = time(NULL);
  gtg_roll_day(now);
  gtg_roll_week(now);
  int32_t sets = gtg_read(GTG_KEY_DONE_TODAY, 0);
  int32_t reps_today = persist_exists(GTG_KEY_REPS_TODAY) ? persist_read_int(GTG_KEY_REPS_TODAY)
                                                          : 0;

  prv_draw_text(ctx, "Today", FONT_KEY_GOTHIC_18, GRect(0, 0, w, 22), GTextAlignmentCenter,
                GColorLightGray);
  snprintf(sets_buf, sizeof(sets_buf), "%d", (int)sets);
  prv_draw_text(ctx, sets_buf, FONT_KEY_LECO_42_NUMBERS, GRect(0, 20, w, 48), GTextAlignmentCenter,
                GColorWhite);
  snprintf(detail_buf, sizeof(detail_buf), "set%s · %d reps", sets == 1 ? "" : "s", (int)reps_today);
  prv_draw_text(ctx, detail_buf, FONT_KEY_GOTHIC_18, GRect(0, 66, w, 22), GTextAlignmentCenter,
                GColorWhite);

  prv_draw_chart(ctx, GRect(10, 96, w - 20, h - 96 - 66), sets);

  int16_t history[GTG_HISTORY_DAYS];
  gtg_read_history(history);
  int days_since_monday = (localtime(&now)->tm_wday + 6) % 7;
  int32_t week_sets = sets;
  for (int i = 0; i < days_since_monday && i < GTG_HISTORY_DAYS; i++) {
    week_sets += history[i];
  }
  snprintf(week_buf, sizeof(week_buf), "This week: %d set%s", (int)week_sets,
           week_sets == 1 ? "" : "s");
  prv_draw_text(ctx, week_buf, FONT_KEY_GOTHIC_14, GRect(0, h - 62, w, 18), GTextAlignmentCenter,
                GColorLightGray);

  if (gtg_read(GTG_KEY_PAUSED, 0)) {
    snprintf(status_buf, sizeof(status_buf), "Paused");
  } else {
    int32_t next_reps = gtg_reps(gtg_next_exercise());
    static char next_buf[24];
    if (next_reps) {
      snprintf(next_buf, sizeof(next_buf), "%d %s", (int)next_reps, gtg_exercise_name());
    } else {
      snprintf(next_buf, sizeof(next_buf), "%s test", gtg_exercise_name());
    }
    snprintf(status_buf, sizeof(status_buf), "Next: %s · %d-%dh · %d min", next_buf,
             (int)gtg_setting(GTG_KEY_START_HOUR), (int)gtg_setting(GTG_KEY_END_HOUR),
             (int)gtg_setting(GTG_KEY_SIT_MINUTES));
  }
  prv_draw_text(ctx, status_buf, FONT_KEY_GOTHIC_14, GRect(0, h - 44, w, 18), GTextAlignmentCenter,
                GColorLightGray);
  prv_draw_text(ctx, "settings ›", FONT_KEY_GOTHIC_14_BOLD, GRect(0, h - 24, w - 6, 18),
                GTextAlignmentRight, PBL_IF_COLOR_ELSE(GColorChromeYellow, GColorWhite));
}

static void prv_select(ClickRecognizerRef recognizer, void *context) {
  settings_window_push();
}

static void prv_click_config(void *context) {
  window_single_click_subscribe(BUTTON_ID_SELECT, prv_select);
  window_single_click_subscribe(BUTTON_ID_DOWN, prv_select);
}

static void prv_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  s_canvas = layer_create(layer_get_bounds(root));
  layer_set_update_proc(s_canvas, prv_update);
  layer_add_child(root, s_canvas);
}

static void prv_appear(Window *window) {
  layer_mark_dirty(s_canvas);
}

static void prv_unload(Window *window) {
  layer_destroy(s_canvas);
  window_destroy(s_window);
  s_window = NULL;
}

void home_window_refresh(void) {
  if (s_window) {
    layer_mark_dirty(s_canvas);
  }
}

void home_window_push(void) {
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
