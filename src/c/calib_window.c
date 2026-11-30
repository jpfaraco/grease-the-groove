#include "windows.h"
#include "gtg_shared.h"

// Sensor test: records accelerometer (25 Hz) and heart rate while João does a set, then asks how
// many reps he did. Everything goes to APP_LOG so it can be captured with `pebble logs --phone`.
// Line format (comma separated):
//   S,<exercise>,<t0_ms>            start (baseline begins)
//   G,<t_ms>                        countdown over, start the set
//   A,<seq>,<t_ms>,x,y,z,...        5 accel samples per line, t_ms of the first sample
//   H,<t_ms>,<bpm>,<ppi_ms>         heart rate update
//   E,<t_ms>                        João pressed done
//   R,<reps>                        reps João reported

typedef enum { CALIB_IDLE, CALIB_COUNTDOWN, CALIB_RECORDING, CALIB_ASK, CALIB_SAVED } CalibState;

#define COUNTDOWN_S 5
#define SAMPLES_PER_LINE 5

static Window *s_window;
static TextLayer *s_title;
static TextLayer *s_big;
static TextLayer *s_hint;
static AppTimer *s_timer;
static CalibState s_state;
static int s_exercise;
static int s_seconds;
static int32_t s_reps;
static uint32_t s_seq;
static uint64_t s_t0;
static char s_big_buf[16];
static char s_title_buf[32];

static uint64_t prv_now_ms(void) {
  time_t s;
  uint16_t ms;
  time_ms(&s, &ms);
  return (uint64_t)s * 1000 + ms;
}

static int prv_rel(uint64_t t) {
  return (int)(t - s_t0);
}

static void prv_accel(AccelData *data, uint32_t n) {
  static char line[160];
  int len = snprintf(line, sizeof(line), "A,%lu,%d", (unsigned long)s_seq++, prv_rel(data[0].timestamp));
  for (uint32_t i = 0; i < n && len < (int)sizeof(line) - 24; i++) {
    len += snprintf(line + len, sizeof(line) - len, ",%d,%d,%d", data[i].x, data[i].y, data[i].z);
  }
  APP_LOG(APP_LOG_LEVEL_INFO, "%s", line);
}

static void prv_health(HealthEventType event, void *context) {
  if (event == HealthEventHeartRateUpdate) {
    APP_LOG(APP_LOG_LEVEL_INFO, "H,%d,%d,%d", prv_rel(prv_now_ms()),
            (int)health_service_peek_current_value(HealthMetricHeartRateBPM),
            (int)health_service_peek_hrv_ppi_ms());
  }
}

static void prv_stop_sensors(void) {
  accel_data_service_unsubscribe();
  health_service_events_unsubscribe();
  health_service_set_heart_rate_sample_period(0);
  health_service_set_hrv_sample_period(0);
}

static void prv_render(void) {
  switch (s_state) {
    case CALIB_IDLE:
      snprintf(s_title_buf, sizeof(s_title_buf), "Sensor test");
      snprintf(s_big_buf, sizeof(s_big_buf), "%s", GTG_EXERCISES[s_exercise]);
      text_layer_set_font(s_big, fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD));
      text_layer_set_text(s_hint, "up/down: exercise\nselect: start");
      break;
    case CALIB_COUNTDOWN:
      snprintf(s_title_buf, sizeof(s_title_buf), "Get in position");
      snprintf(s_big_buf, sizeof(s_big_buf), "%d", COUNTDOWN_S - s_seconds);
      text_layer_set_font(s_big, fonts_get_system_font(FONT_KEY_LECO_42_NUMBERS));
      text_layer_set_text(s_hint, "stay still until the buzz");
      break;
    case CALIB_RECORDING:
      snprintf(s_title_buf, sizeof(s_title_buf), "Go: %s", GTG_EXERCISES[s_exercise]);
      snprintf(s_big_buf, sizeof(s_big_buf), "%d:%02d", s_seconds / 60, s_seconds % 60);
      text_layer_set_font(s_big, fonts_get_system_font(FONT_KEY_LECO_42_NUMBERS));
      text_layer_set_text(s_hint, "select when done");
      break;
    case CALIB_ASK:
      snprintf(s_title_buf, sizeof(s_title_buf), "How many reps?");
      snprintf(s_big_buf, sizeof(s_big_buf), "%d", (int)s_reps);
      text_layer_set_font(s_big, fonts_get_system_font(FONT_KEY_LECO_42_NUMBERS));
      text_layer_set_text(s_hint, "up/down to change\nselect to save");
      break;
    case CALIB_SAVED:
      snprintf(s_title_buf, sizeof(s_title_buf), "Saved");
      snprintf(s_big_buf, sizeof(s_big_buf), "%d %s", (int)s_reps, GTG_EXERCISES[s_exercise]);
      text_layer_set_font(s_big, fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD));
      text_layer_set_text(s_hint, "select: another set\nback: exit");
      break;
  }
  text_layer_set_text(s_title, s_title_buf);
  text_layer_set_text(s_big, s_big_buf);
}

static void prv_tick(void *data) {
  s_seconds++;
  if (s_state == CALIB_COUNTDOWN && s_seconds >= COUNTDOWN_S) {
    s_state = CALIB_RECORDING;
    s_seconds = 0;
    APP_LOG(APP_LOG_LEVEL_INFO, "G,%d", prv_rel(prv_now_ms()));
    vibes_short_pulse();
  }
  prv_render();
  s_timer = app_timer_register(1000, prv_tick, NULL);
}

static void prv_start(void) {
  s_seq = 0;
  s_seconds = 0;
  s_t0 = prv_now_ms();
  APP_LOG(APP_LOG_LEVEL_INFO, "S,%s,%lu", GTG_EXERCISES[s_exercise], (unsigned long)(s_t0 % 100000000));
  health_service_set_heart_rate_sample_period(1);
  health_service_set_hrv_sample_period(1);
  health_service_events_subscribe(prv_health, NULL);
  accel_data_service_subscribe(SAMPLES_PER_LINE, prv_accel);
  accel_service_set_sampling_rate(ACCEL_SAMPLING_25HZ);
  s_state = CALIB_COUNTDOWN;
  prv_render();
  s_timer = app_timer_register(1000, prv_tick, NULL);
}

static void prv_finish(void) {
  APP_LOG(APP_LOG_LEVEL_INFO, "E,%d", prv_rel(prv_now_ms()));
  if (s_timer) {
    app_timer_cancel(s_timer);
    s_timer = NULL;
  }
  prv_stop_sensors();
  vibes_short_pulse();
  s_reps = gtg_reps(s_exercise) ? gtg_reps(s_exercise) : 10;
  s_state = CALIB_ASK;
  prv_render();
}

static void prv_select(ClickRecognizerRef recognizer, void *context) {
  switch (s_state) {
    case CALIB_IDLE:
    case CALIB_SAVED:
      prv_start();
      break;
    case CALIB_RECORDING:
      prv_finish();
      break;
    case CALIB_ASK:
      APP_LOG(APP_LOG_LEVEL_INFO, "R,%d", (int)s_reps);
      s_state = CALIB_SAVED;
      prv_render();
      break;
    default:
      break;
  }
}

static void prv_up(ClickRecognizerRef recognizer, void *context) {
  if (s_state == CALIB_IDLE) {
    s_exercise = (s_exercise + GTG_EXERCISE_COUNT - 1) % GTG_EXERCISE_COUNT;
  } else if (s_state == CALIB_ASK && s_reps < 200) {
    s_reps++;
  }
  prv_render();
}

static void prv_down(ClickRecognizerRef recognizer, void *context) {
  if (s_state == CALIB_IDLE) {
    s_exercise = (s_exercise + 1) % GTG_EXERCISE_COUNT;
  } else if (s_state == CALIB_ASK && s_reps > 0) {
    s_reps--;
  }
  prv_render();
}

static void prv_click_config(void *context) {
  window_single_click_subscribe(BUTTON_ID_SELECT, prv_select);
  window_single_repeating_click_subscribe(BUTTON_ID_UP, 120, prv_up);
  window_single_repeating_click_subscribe(BUTTON_ID_DOWN, 120, prv_down);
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
  s_title = prv_text(root, GRect(0, 12, w, 30), FONT_KEY_GOTHIC_24_BOLD, GColorWhite);
  s_big = prv_text(root, GRect(0, mid - 30, w, 50), FONT_KEY_LECO_42_NUMBERS,
                   PBL_IF_COLOR_ELSE(GColorChromeYellow, GColorWhite));
  s_hint = prv_text(root, GRect(4, b.size.h - 48, w - 8, 44), FONT_KEY_GOTHIC_18, GColorLightGray);
  s_state = CALIB_IDLE;
  s_exercise = gtg_next_exercise();
  prv_render();
}

static void prv_unload(Window *window) {
  if (s_timer) {
    app_timer_cancel(s_timer);
    s_timer = NULL;
  }
  if (s_state == CALIB_COUNTDOWN || s_state == CALIB_RECORDING) {
    APP_LOG(APP_LOG_LEVEL_INFO, "E,%d", prv_rel(prv_now_ms()));
    APP_LOG(APP_LOG_LEVEL_INFO, "R,-1");
    prv_stop_sensors();
  }
  text_layer_destroy(s_title);
  text_layer_destroy(s_big);
  text_layer_destroy(s_hint);
  window_destroy(s_window);
  s_window = NULL;
}

void calib_window_push(void) {
  s_window = window_create();
  window_set_background_color(s_window, GColorBlack);
  window_set_click_config_provider(s_window, prv_click_config);
  window_set_window_handlers(s_window, (WindowHandlers){
      .load = prv_load,
      .unload = prv_unload,
  });
  window_stack_push(s_window, true);
}
