#include "windows.h"
#include "gtg_shared.h"

static Window *s_window;
static TextLayer *s_title;
static TextLayer *s_value;
static TextLayer *s_unit;
static TextLayer *s_hint;
static char s_value_buf[12];

static const char *s_title_text;
static uint32_t s_key;
static int32_t s_min, s_max, s_step, s_current;
static PickerFormat s_format;

static void prv_render(void) {
  if (s_format == PICKER_HOUR) {
    snprintf(s_value_buf, sizeof(s_value_buf), "%d:00", (int)s_current);
  } else {
    snprintf(s_value_buf, sizeof(s_value_buf), "%d", (int)s_current);
  }
  text_layer_set_text(s_value, s_value_buf);
}

static void prv_up(ClickRecognizerRef recognizer, void *context) {
  s_current = s_current + s_step > s_max ? s_max : s_current + s_step;
  prv_render();
}

static void prv_down(ClickRecognizerRef recognizer, void *context) {
  s_current = s_current - s_step < s_min ? s_min : s_current - s_step;
  prv_render();
}

static void prv_select(ClickRecognizerRef recognizer, void *context) {
  persist_write_int(s_key, s_current);
  window_stack_remove(s_window, true);
}

static void prv_click_config(void *context) {
  window_single_repeating_click_subscribe(BUTTON_ID_UP, 120, prv_up);
  window_single_repeating_click_subscribe(BUTTON_ID_DOWN, 120, prv_down);
  window_single_click_subscribe(BUTTON_ID_SELECT, prv_select);
}

static TextLayer *prv_text(Layer *parent, GRect frame, const char *font, GColor color) {
  TextLayer *layer = text_layer_create(frame);
  text_layer_set_background_color(layer, GColorClear);
  text_layer_set_text_color(layer, color);
  text_layer_set_font(layer, fonts_get_system_font(font));
  text_layer_set_text_alignment(layer, GTextAlignmentCenter);
  layer_add_child(parent, text_layer_get_layer(layer));
  return layer;
}

static void prv_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  GRect b = layer_get_bounds(root);
  int16_t w = b.size.w;
  int16_t mid = b.size.h / 2;

  s_title = prv_text(root, GRect(0, 10, w, 30), FONT_KEY_GOTHIC_24_BOLD, GColorWhite);
  s_value = prv_text(root, GRect(0, mid - 34, w, 50), FONT_KEY_LECO_42_NUMBERS,
                     PBL_IF_COLOR_ELSE(GColorChromeYellow, GColorWhite));
  s_unit = prv_text(root, GRect(0, mid + 16, w, 24), FONT_KEY_GOTHIC_18, GColorLightGray);
  s_hint = prv_text(root, GRect(0, b.size.h - 26, w, 20), FONT_KEY_GOTHIC_14, GColorLightGray);

  text_layer_set_text(s_title, s_title_text);
  text_layer_set_text(s_unit, s_format == PICKER_MINUTES ? "minutes" : "");
  text_layer_set_text(s_hint, "up/down to change, select to save");
  prv_render();
}

static void prv_unload(Window *window) {
  text_layer_destroy(s_title);
  text_layer_destroy(s_value);
  text_layer_destroy(s_unit);
  text_layer_destroy(s_hint);
  window_destroy(s_window);
  s_window = NULL;
}

void picker_window_push(const char *title, uint32_t key, int32_t min, int32_t max, int32_t step,
                        PickerFormat format) {
  s_title_text = title;
  s_key = key;
  s_min = min;
  s_max = max;
  s_step = step;
  s_format = format;
  s_current = gtg_setting(key);
  if (s_current < min) {
    s_current = min;
  }
  if (s_current > max) {
    s_current = max;
  }

  s_window = window_create();
  window_set_background_color(s_window, GColorBlack);
  window_set_click_config_provider(s_window, prv_click_config);
  window_set_window_handlers(s_window, (WindowHandlers){
      .load = prv_load,
      .unload = prv_unload,
  });
  window_stack_push(s_window, true);
}
