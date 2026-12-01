#include "windows.h"
#include "figure.h"
#include "gtg_shared.h"
#include "repcount.h"

// The nudge. OFFER shows the exercise and reps (Up = start, Down = not now). After Start the
// watch waits a few seconds for João to get in position, buzzes, counts reps live and closes the
// set when the movement stops for a few seconds (or on a button press). The pace of the set then
// adjusts the reps for that exercise.

typedef enum { P_OFFER, P_POSITION, P_COUNTING, P_ASK, P_RESULT } PromptState;

#define FRAME_MS 50
#define POSITION_MS 4000
#define IDLE_END_MS 4000
#define IDLE_END_AFTER_TARGET_MS 2000
#define NO_REPS_END_MS 30000
#define MAX_SET_MS 150000
#define SLOW_PCT 120
#define EASY_PCT 110
#define EASY_SETS_TO_ADD 3

static Window *s_window;
static Layer *s_canvas;
static AppTimer *s_frame_timer;
static PromptState s_state;
static int s_exercise;
static int32_t s_target;
static uint32_t s_elapsed;
static uint64_t s_go_ms;
static uint64_t s_last_ms;
static RepCounter s_rc;
static int s_counted;
static bool s_test;
static int32_t s_ask;
static bool s_by_button;
static bool s_target_buzzed;
static bool s_manual;  // opened from "Do a set now", not by the worker
static bool s_demo;    // dev store tour: a frozen screen, no sensors, nothing saved
static int s_demo_live;
static int32_t s_demo_frame_ms = -1;  // >= 0 freezes the figure at that point of the move
static char s_result_line[48];
static char s_result_sub[64];

static uint64_t prv_now_ms(void) {
  time_t s;
  uint16_t ms;
  time_ms(&s, &ms);
  return (uint64_t)s * 1000 + ms;
}

static void prv_accel(AccelData *data, uint32_t n) {
  if (s_state != P_COUNTING) {
    return;
  }
  for (uint32_t i = 0; i < n; i++) {
    repcount_add(&s_rc, data[i].x, data[i].y, data[i].z, (uint32_t)(data[i].timestamp - s_go_ms));
  }
#ifdef GTG_DEV
  // Same format as the Sensor test, so real sets can be replayed in tools/repcount_test.c.
  static uint32_t seq;
  static char line[160];
  int len = snprintf(line, sizeof(line), "A,%lu,%d", (unsigned long)seq++,
                     (int)(data[0].timestamp - s_go_ms));
  for (uint32_t i = 0; i < n && len < (int)sizeof(line) - 24; i++) {
    len += snprintf(line + len, sizeof(line) - len, ",%d,%d,%d", data[i].x, data[i].y, data[i].z);
  }
  APP_LOG(APP_LOG_LEVEL_INFO, "%s", line);
#endif
}

static void prv_stop_accel(void) {
  accel_data_service_unsubscribe();
}

static void prv_exit(void) {
  if (s_manual) {
    window_stack_remove(s_window, true);
  } else {
    window_stack_pop_all(true);
  }
}

typedef enum { WHY_TEST, WHY_FEWER, WHY_SLOWED, WHY_EASY_UP, WHY_EASY, WHY_SAME } Why;

// Updates the reps for this exercise from the set the watch just saw. A test set sets them to
// half of what João did. A normal set goes down one when he clearly did fewer than asked (the
// counter can be off by one) or slowed down by SLOW_PCT at the end, and up one after
// EASY_SETS_TO_ADD easy sets in a row. Returns the reason, shown on the result screen.
static Why prv_adjust(int counted, int slowdown_pct, int32_t *easy_out) {
  Why why = WHY_SAME;
  int32_t reps = s_target;
  int32_t easy = gtg_read(GTG_KEY_EASY_BASE + s_exercise, 0);
  if (s_test) {
    reps = counted > 1 ? (counted + 1) / 2 : 1;
    easy = 0;
    why = WHY_TEST;
  } else if (counted + 1 < s_target) {
    reps = reps > 1 ? reps - 1 : 1;
    easy = 0;
    why = WHY_FEWER;
  } else if (slowdown_pct >= SLOW_PCT) {
    reps = reps > 1 ? reps - 1 : 1;
    easy = 0;
    why = WHY_SLOWED;
  } else if (slowdown_pct <= EASY_PCT) {
    easy++;
    why = WHY_EASY;
    if (easy >= EASY_SETS_TO_ADD) {
      reps = reps < GTG_MAX_REPS ? reps + 1 : reps;
      easy = 0;
      why = WHY_EASY_UP;
    }
  } else {
    easy = 0;
  }
  persist_write_int(GTG_KEY_REPS_BASE + s_exercise, reps);
  persist_write_int(GTG_KEY_EASY_BASE + s_exercise, easy);
  *easy_out = easy;
  return why;
}

static void prv_record(int counted, int slowdown_pct, int median_ms) {
  s_counted = counted;
  time_t now = time(NULL);
  gtg_roll_day(now);
  gtg_roll_week(now);
  persist_write_int(GTG_KEY_DONE_TODAY, gtg_read(GTG_KEY_DONE_TODAY, 0) + 1);
  persist_write_int(GTG_KEY_REPS_TODAY, gtg_read(GTG_KEY_REPS_TODAY, 0) + counted);
  gtg_add_reps(s_exercise, counted);
  persist_write_int(GTG_KEY_WEEK_DONE, gtg_read(GTG_KEY_WEEK_DONE, 0) + 1);
  if (!s_manual) {
    persist_write_int(GTG_KEY_PENDING, 0);
  } else {
    // An ad hoc set counts as a nudge done for spacing: the next nudge waits the minimum gap.
    // It does not use up the daily nudge limit.
    persist_write_int(GTG_KEY_LAST_PROMPT, (int32_t)now);
  }

  int32_t easy = 0;
  Why why = prv_adjust(counted, slowdown_pct, &easy);
  if (s_exercise == gtg_next_exercise()) {
    gtg_advance_exercise();
  }
  persist_write_int(GTG_KEY_HAS_DATA, 1);
  phone_sync_backup();
  APP_LOG(APP_LOG_LEVEL_INFO, "N,%s,%d,%d,%d,%d,%d,%d", GTG_EXERCISES[s_exercise], (int)s_target,
          counted, slowdown_pct, median_ms, s_by_button ? 1 : 0, s_test ? 1 : 0);

  static const uint32_t segments[] = {60, 80, 60};
  vibes_enqueue_custom_pattern((VibePattern){.durations = segments, .num_segments = 3});

  snprintf(s_result_line, sizeof(s_result_line), "Nice. %d %s", counted, GTG_EXERCISES[s_exercise]);
  int32_t next = gtg_reps(s_exercise);
  switch (why) {
    case WHY_TEST:
      snprintf(s_result_sub, sizeof(s_result_sub), "Your sets will be %d, half of this", (int)next);
      break;
    case WHY_FEWER:
      snprintf(s_result_sub, sizeof(s_result_sub), "%d of %d, so next time %d", counted, (int)s_target,
               (int)next);
      break;
    case WHY_SLOWED:
      snprintf(s_result_sub, sizeof(s_result_sub), "You slowed down at the end, next time %d", (int)next);
      break;
    case WHY_EASY_UP:
      snprintf(s_result_sub, sizeof(s_result_sub), "Easy three times in a row, next time %d", (int)next);
      break;
    case WHY_EASY:
      snprintf(s_result_sub, sizeof(s_result_sub), "Easy pace. %d more for +1 rep",
               (int)(EASY_SETS_TO_ADD - easy));
      break;
    default:
      s_result_sub[0] = '\0';
      break;
  }
  s_state = P_RESULT;
  s_elapsed = 0;
}

static void prv_finish(bool by_button) {
  prv_stop_accel();
#ifdef GTG_DEV
  APP_LOG(APP_LOG_LEVEL_INFO, "E,%d", (int)(prv_now_ms() - s_go_ms));
#endif
  s_by_button = by_button;
  RepResult r = repcount_final(&s_rc);
  if (r.reps == 0) {
    // The sensor saw nothing: ask instead of guessing.
    s_ask = s_test ? 10 : s_target;
    s_state = P_ASK;
    s_elapsed = 0;
    return;
  }
  prv_record(r.reps, r.slowdown_pct, r.median_interval_ms);
}

static void prv_frame(void *data) {
  s_frame_timer = app_timer_register(FRAME_MS, prv_frame, NULL);
  s_elapsed += FRAME_MS;
  uint64_t now = prv_now_ms();
  if (s_demo) {
    layer_mark_dirty(s_canvas);
    return;
  }

  switch (s_state) {
    case P_OFFER:
      if (s_elapsed >= GTG_PROMPT_TIMEOUT_MS) {
        if (!s_manual) {
          gtg_advance_exercise();
          persist_write_int(GTG_KEY_PENDING, 0);
        }
        prv_exit();
        return;
      }
      break;
    case P_POSITION:
      if (s_elapsed >= POSITION_MS) {
        s_state = P_COUNTING;
        s_elapsed = 0;
        s_target_buzzed = false;
        s_go_ms = now;
        repcount_init(&s_rc);
#ifdef GTG_DEV
        APP_LOG(APP_LOG_LEVEL_INFO, "S,%s,0", GTG_EXERCISES[s_exercise]);
        APP_LOG(APP_LOG_LEVEL_INFO, "G,0");
#endif
        vibes_short_pulse();
      }
      break;
    case P_COUNTING: {
      uint32_t t = (uint32_t)(now - s_go_ms);
      int live = repcount_live(&s_rc);
      bool has_reps = live > 0;
      // Don't make me think: buzz when the target is reached, so there is nothing to count.
      if (!s_test && !s_target_buzzed && live >= s_target) {
        s_target_buzzed = true;
        vibes_double_pulse();
      }
      // After the target buzz, end sooner so getting up is not counted as reps.
      uint32_t idle_end = s_target_buzzed ? IDLE_END_AFTER_TARGET_MS : IDLE_END_MS;
      if ((has_reps && repcount_idle_ms(&s_rc, t) >= idle_end) ||
          (!has_reps && t >= NO_REPS_END_MS) || t >= MAX_SET_MS) {
        prv_finish(false);
      }
      break;
    }
    case P_ASK:
      if (s_elapsed >= GTG_PROMPT_TIMEOUT_MS) {
        prv_record(s_ask, 100, 0);
      }
      break;
    case P_RESULT:
      if (s_elapsed >= 4500) {
        prv_exit();
        return;
      }
      break;
  }
  s_last_ms = now;
  layer_mark_dirty(s_canvas);
}

static void prv_text(GContext *ctx, const char *text, const char *font, GRect box, GColor color) {
  graphics_context_set_text_color(ctx, color);
  graphics_draw_text(ctx, text, fonts_get_system_font(font), box, GTextOverflowModeWordWrap,
                     GTextAlignmentCenter, NULL);
}

static void prv_hint(GContext *ctx, const char *text, GRect box) {
  graphics_context_set_text_color(ctx, PBL_IF_COLOR_ELSE(GColorChromeYellow, GColorWhite));
  graphics_draw_text(ctx, text, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD), box,
                     GTextOverflowModeFill, GTextAlignmentRight, NULL);
}

static void prv_update(Layer *layer, GContext *ctx) {
  GRect b = layer_get_bounds(layer);
  int16_t w = b.size.w, h = b.size.h;
  static char buf[32];

  switch (s_state) {
    case P_OFFER: {
      int16_t size = 96;
      figure_draw(ctx, GRect((w - size) / 2, 22, size, size), s_exercise,
                  s_demo && s_demo_frame_ms >= 0 ? (uint32_t)s_demo_frame_ms : s_elapsed);
      if (s_test) {
        snprintf(buf, sizeof(buf), "%s test", GTG_EXERCISES[s_exercise]);
      } else {
        snprintf(buf, sizeof(buf), "%d %s", (int)s_target, GTG_EXERCISES[s_exercise]);
      }
      prv_text(ctx, buf, FONT_KEY_GOTHIC_28_BOLD, GRect(0, 124, w, 34), GColorWhite);
      prv_text(ctx, s_test ? "as many clean reps as you can, stop before it gets ugly"
                           : "easy pace, stop before it gets hard",
               FONT_KEY_GOTHIC_18, GRect(10, 156, w - 20, 44), GColorLightGray);
      prv_hint(ctx, "start", GRect(0, 2, w - 6, 24));
      prv_hint(ctx, "not now", GRect(0, h - 28, w - 6, 24));
      break;
    }
    case P_POSITION: {
      prv_text(ctx, "Get in position", FONT_KEY_GOTHIC_28_BOLD, GRect(0, 40, w, 34), GColorWhite);
      snprintf(buf, sizeof(buf), "%d", (int)((POSITION_MS - s_elapsed + 999) / 1000));
      prv_text(ctx, buf, FONT_KEY_LECO_42_NUMBERS, GRect(0, 84, w, 50),
               PBL_IF_COLOR_ELSE(GColorChromeYellow, GColorWhite));
      prv_text(ctx, "go on the buzz", FONT_KEY_GOTHIC_18, GRect(0, 140, w, 24), GColorLightGray);
      break;
    }
    case P_COUNTING: {
      snprintf(buf, sizeof(buf), "%d", s_demo ? s_demo_live : repcount_live(&s_rc));
      prv_text(ctx, buf, FONT_KEY_LECO_42_NUMBERS, GRect(0, 50, w, 50),
               PBL_IF_COLOR_ELSE(GColorChromeYellow, GColorWhite));
      if (s_test) {
        snprintf(buf, sizeof(buf), "%s test", GTG_EXERCISES[s_exercise]);
      } else {
        snprintf(buf, sizeof(buf), "of %d %s", (int)s_target, GTG_EXERCISES[s_exercise]);
      }
      prv_text(ctx, buf, FONT_KEY_GOTHIC_24_BOLD, GRect(0, 104, w, 30), GColorWhite);
      prv_text(ctx, s_test ? "stops by itself when you do"
                           : (s_target_buzzed ? "that's it, you can stop" : "it buzzes when you're there"),
               FONT_KEY_GOTHIC_18, GRect(10, 140, w - 20, 44), GColorLightGray);
      prv_hint(ctx, "done", GRect(0, 2, w - 6, 24));
      break;
    }
    case P_ASK:
      prv_text(ctx, "How many did you do?", FONT_KEY_GOTHIC_24_BOLD, GRect(6, 30, w - 12, 60),
               GColorWhite);
      snprintf(buf, sizeof(buf), "%d", (int)s_ask);
      prv_text(ctx, buf, FONT_KEY_LECO_42_NUMBERS, GRect(0, 90, w, 50),
               PBL_IF_COLOR_ELSE(GColorChromeYellow, GColorWhite));
      prv_text(ctx, "up/down to change, select to save", FONT_KEY_GOTHIC_18,
               GRect(10, 150, w - 20, 44), GColorLightGray);
      break;
    case P_RESULT:
      prv_text(ctx, s_result_line, FONT_KEY_GOTHIC_28_BOLD, GRect(6, 56, w - 12, 64), GColorWhite);
      prv_text(ctx, s_result_sub, FONT_KEY_GOTHIC_18, GRect(12, 128, w - 24, 48), GColorLightGray);
      break;
  }
}

static void prv_up(ClickRecognizerRef recognizer, void *context) {
  if (s_state == P_OFFER) {
    s_state = P_POSITION;
    s_elapsed = 0;
    accel_data_service_subscribe(5, prv_accel);
    accel_service_set_sampling_rate(ACCEL_SAMPLING_25HZ);
  } else if (s_state == P_COUNTING || s_state == P_POSITION) {
    if (s_state == P_POSITION) {
      repcount_init(&s_rc);
    }
    prv_finish(true);
  } else if (s_state == P_ASK && s_ask < 200) {
    s_ask++;
  }
  layer_mark_dirty(s_canvas);
}

static void prv_down(ClickRecognizerRef recognizer, void *context) {
  if (s_state == P_OFFER) {
    if (!s_manual) {
      gtg_advance_exercise();
      persist_write_int(GTG_KEY_PENDING, 0);
    }
    prv_exit();
  } else if (s_state == P_COUNTING) {
    prv_finish(true);
  } else if (s_state == P_ASK && s_ask > 1) {
    s_ask--;
    layer_mark_dirty(s_canvas);
  }
}

static void prv_select(ClickRecognizerRef recognizer, void *context) {
  if (s_state == P_COUNTING) {
    prv_finish(true);
  } else if (s_state == P_ASK) {
    prv_record(s_ask, 100, 0);
  }
}

static void prv_click_config(void *context) {
  window_single_click_subscribe(BUTTON_ID_UP, prv_up);
  window_single_click_subscribe(BUTTON_ID_DOWN, prv_down);
  window_single_click_subscribe(BUTTON_ID_SELECT, prv_select);
}

static void prv_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  s_canvas = layer_create(layer_get_bounds(root));
  layer_set_update_proc(s_canvas, prv_update);
  layer_add_child(root, s_canvas);
  s_frame_timer = app_timer_register(FRAME_MS, prv_frame, NULL);
}

static void prv_unload(Window *window) {
  if (s_frame_timer) {
    app_timer_cancel(s_frame_timer);
    s_frame_timer = NULL;
  }
  prv_stop_accel();
  layer_destroy(s_canvas);
  window_destroy(s_window);
  s_window = NULL;
}

static void prv_push(int exercise, bool manual);

void prompt_window_push(void) {
  prv_push(gtg_next_exercise(), false);
}

void prompt_window_push_exercise(int exercise) {
  prv_push(exercise, true);
}

static void prv_push(int exercise, bool manual) {
  s_demo = false;
  s_exercise = exercise;
  s_manual = manual;
  s_target = gtg_reps(s_exercise);
  s_test = s_target == 0;
  s_state = P_OFFER;
  s_elapsed = 0;
  s_window = window_create();
  window_set_background_color(s_window, GColorBlack);
  window_set_click_config_provider(s_window, prv_click_config);
  window_set_window_handlers(s_window, (WindowHandlers){
      .load = prv_load,
      .unload = prv_unload,
  });
  window_stack_push(s_window, true);
  vibes_short_pulse();
}

#ifdef GTG_DEV
// Store tour: shows one screen of a set (0 offer, 1 counting, 2 result) with sample values.
void prompt_window_demo_frame(int32_t ms) {
  s_demo_frame_ms = ms;
  if (s_canvas) {
    layer_mark_dirty(s_canvas);
  }
}

void prompt_window_push_demo(int stage) {
  s_demo = true;
  s_demo_frame_ms = -1;
  s_exercise = 0;
  s_manual = true;
  s_target = 8;
  s_test = false;
  s_target_buzzed = false;
  s_demo_live = 5;
  s_elapsed = 0;
  s_state = stage == 0 ? P_OFFER : stage == 1 ? P_COUNTING : P_RESULT;
  snprintf(s_result_line, sizeof(s_result_line), "Nice. 8 push-ups");
  snprintf(s_result_sub, sizeof(s_result_sub), "Easy pace. 2 more for +1 rep");
  s_window = window_create();
  window_set_background_color(s_window, GColorBlack);
  window_set_window_handlers(s_window, (WindowHandlers){
      .load = prv_load,
      .unload = prv_unload,
  });
  window_stack_push(s_window, false);
}
#endif
