#include <pebble.h>
#include "gtg_shared.h"

static Window *s_window;
static TextLayer *s_top_hint;
static TextLayer *s_number;
static TextLayer *s_label;
static TextLayer *s_status;
static TextLayer *s_bottom_hint;
static AppTimer *s_timer;
static bool s_prompt;
static char s_number_buf[8];
static char s_status_buf[48];

static void prv_exit(void *data) {
  s_timer = NULL;
  window_stack_pop_all(true);
}

static void prv_exit_after(uint32_t ms) {
  if (s_timer) {
    app_timer_reschedule(s_timer, ms);
  } else {
    s_timer = app_timer_register(ms, prv_exit, NULL);
  }
}

static void prv_update_status(void) {
  int32_t sets = gtg_read(GTG_KEY_DONE_TODAY, 0);
  snprintf(s_status_buf, sizeof(s_status_buf), "%d set%s today", (int)sets, sets == 1 ? "" : "s");
  text_layer_set_text(s_status, s_status_buf);
}

static void prv_done(ClickRecognizerRef recognizer, void *context) {
  time_t now = time(NULL);
  gtg_roll_day(now);
  gtg_roll_week(now);
  persist_write_int(GTG_KEY_DONE_TODAY, gtg_read(GTG_KEY_DONE_TODAY, 0) + 1);
  if (s_prompt) {
    persist_write_int(GTG_KEY_WEEK_DONE, gtg_read(GTG_KEY_WEEK_DONE, 0) + 1);
  }
  persist_write_int(GTG_KEY_PENDING, 0);
  s_prompt = false;

  static const uint32_t segments[] = {60, 80, 60};
  vibes_enqueue_custom_pattern((VibePattern){.durations = segments, .num_segments = 3});

  text_layer_set_text(s_top_hint, "");
  text_layer_set_text(s_bottom_hint, "");
  text_layer_set_text(s_label, "Nice.");
  prv_update_status();
  prv_exit_after(1500);
}

static void prv_skip(ClickRecognizerRef recognizer, void *context) {
  persist_write_int(GTG_KEY_PENDING, 0);
  window_stack_pop_all(true);
}

static void prv_click_config(void *context) {
  window_single_click_subscribe(BUTTON_ID_UP, prv_done);
  window_single_click_subscribe(BUTTON_ID_DOWN, prv_skip);
}

static TextLayer *prv_text(Layer *parent, GRect frame, const char *font, GTextAlignment align) {
  TextLayer *layer = text_layer_create(frame);
  text_layer_set_background_color(layer, GColorClear);
  text_layer_set_text_color(layer, GColorWhite);
  text_layer_set_font(layer, fonts_get_system_font(font));
  text_layer_set_text_alignment(layer, align);
  layer_add_child(parent, text_layer_get_layer(layer));
  return layer;
}

static void prv_window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  GRect b = layer_get_bounds(root);
  int16_t w = b.size.w;
  int16_t mid = b.size.h / 2;

  s_top_hint = prv_text(root, GRect(0, 6, w - 8, 24), FONT_KEY_GOTHIC_18, GTextAlignmentRight);
  s_number = prv_text(root, GRect(0, mid - 62, w, 50), FONT_KEY_LECO_42_NUMBERS, GTextAlignmentCenter);
  s_label = prv_text(root, GRect(0, mid - 8, w, 32), FONT_KEY_GOTHIC_28_BOLD, GTextAlignmentCenter);
  s_status = prv_text(root, GRect(0, mid + 30, w, 24), FONT_KEY_GOTHIC_18, GTextAlignmentCenter);
  s_bottom_hint = prv_text(root, GRect(0, b.size.h - 32, w - 8, 24), FONT_KEY_GOTHIC_18, GTextAlignmentRight);

  int32_t reps = gtg_read(GTG_KEY_REPS, GTG_DEFAULT_REPS);
  snprintf(s_number_buf, sizeof(s_number_buf), "%d", (int)reps);
  text_layer_set_text(s_number, s_number_buf);
  text_layer_set_text(s_label, "push-ups");
  text_layer_set_text(s_top_hint, "done");
  text_layer_set_text(s_bottom_hint, s_prompt ? "not now" : "close");
  prv_update_status();
}

static void prv_window_unload(Window *window) {
  text_layer_destroy(s_top_hint);
  text_layer_destroy(s_number);
  text_layer_destroy(s_label);
  text_layer_destroy(s_status);
  text_layer_destroy(s_bottom_hint);
}

static void prv_init(void) {
  time_t now = time(NULL);
  gtg_roll_day(now);
  gtg_roll_week(now);
  s_prompt = launch_reason() == APP_LAUNCH_WORKER || gtg_read(GTG_KEY_PENDING, 0);

  if (!app_worker_is_running()) {
    app_worker_launch();
  }

  s_window = window_create();
  window_set_background_color(s_window, GColorBlack);
  window_set_click_config_provider(s_window, prv_click_config);
  window_set_window_handlers(s_window, (WindowHandlers){
      .load = prv_window_load,
      .unload = prv_window_unload,
  });
  window_stack_push(s_window, true);

  if (s_prompt) {
    vibes_short_pulse();
    prv_exit_after(GTG_PROMPT_TIMEOUT_MS);
  }
}

static void prv_deinit(void) {
  if (s_prompt) {
    persist_write_int(GTG_KEY_PENDING, 0);
  }
  window_destroy(s_window);
}

int main(void) {
  prv_init();
  app_event_loop();
  prv_deinit();
}
