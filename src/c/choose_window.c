#include "windows.h"
#include "figure.h"
#include "gtg_shared.h"

// "Do a set now": full screen picker. Up/Down browse the exercises with their animated figure,
// Select starts a set of the one on screen. Opens on the exercise the next nudge would ask for.

static const char *const TIPS[GTG_EXERCISE_COUNT] = {
  "Body straight, chest down to the floor",
  "Hips back, thighs down to parallel",
  "Knees bent, curl up to your knees",
  "Hang from a bar, chin over it",
  "Hands on a chair behind you, bend the elbows and push up",
};

#define FRAME_MS 50

#define SLIDE_MS 180

typedef struct {
  int page;
} PageData;

static Window *s_window;
static Layer *s_pages[2];  // the one on screen and the one sliding in
static Layer *s_overlay;
static int s_front;
static Animation *s_anim;
static AppTimer *s_timer;
static int s_page;
static uint32_t s_elapsed;

#ifdef GTG_DEV
#define EXTRA_PAGES 5

// Dev only: fills the history with plausible data so the week and month views can be seen.
static void prv_fill_demo(void) {
  srand(time(NULL));
  int16_t week[GTG_HISTORY_DAYS * GTG_EXERCISE_COUNT];
  int16_t month[GTG_MONTH_DAYS];
  int16_t today[GTG_EXERCISE_COUNT] = {0};
  memset(week, 0, sizeof(week));
  for (int d = 0; d < GTG_MONTH_DAYS; d++) {
    int total = 0;
    if (rand() % 6 != 0) {
      int sets = 2 + rand() % 5;
      for (int s = 0; s < sets; s++) {
        int e = (s % 2 == 0) ? 0 : 1;
        if (rand() % 4 == 0) {
          e = 2 + rand() % 3;
        }
        int reps = (e == 0 ? 6 : 8) + d / 8 + rand() % 3;
        total += reps;
        if (d < GTG_HISTORY_DAYS) {
          week[d * GTG_EXERCISE_COUNT + e] += reps;
        }
      }
    }
    month[d] = total;
  }
  today[0] = 18;
  today[1] = 22;
  today[2] = 12;
  today[3] = 4;
  today[4] = 9;
  persist_write_data(GTG_KEY_WEEK_EX, week, sizeof(week));
  persist_write_data(GTG_KEY_MONTH_TOTAL, month, sizeof(month));
  persist_write_data(GTG_KEY_TODAY_EX, today, sizeof(today));
  persist_write_int(GTG_KEY_DONE_TODAY, 4);
  vibes_short_pulse();
}

static void prv_clear_history(void) {
  int16_t zero[GTG_MONTH_DAYS];
  memset(zero, 0, sizeof(zero));
  persist_write_data(GTG_KEY_WEEK_EX, zero, sizeof(int16_t) * GTG_HISTORY_DAYS * GTG_EXERCISE_COUNT);
  persist_write_data(GTG_KEY_MONTH_TOTAL, zero, sizeof(int16_t) * GTG_MONTH_DAYS);
  persist_write_data(GTG_KEY_TODAY_EX, zero, sizeof(int16_t) * GTG_EXERCISE_COUNT);
  persist_write_data(GTG_KEY_HISTORY, zero, sizeof(int16_t) * GTG_HISTORY_DAYS);
  persist_write_int(GTG_KEY_DONE_TODAY, 0);
  persist_write_int(GTG_KEY_REPS_TODAY, 0);
  vibes_double_pulse();
}
#else
#define EXTRA_PAGES 0
#endif

#define PAGES (GTG_EXERCISE_COUNT + EXTRA_PAGES)

static void prv_frame(void *data) {
  s_elapsed += FRAME_MS;
  layer_mark_dirty(s_pages[0]);
  layer_mark_dirty(s_pages[1]);
  s_timer = app_timer_register(FRAME_MS, prv_frame, NULL);
}

static void prv_triangle(GContext *ctx, GPoint c, bool up, GColor color) {
  int16_t d = up ? -1 : 1;
  GPoint pts[3] = {GPoint(c.x, c.y + d * 4), GPoint(c.x - 5, c.y - d * 3),
                   GPoint(c.x + 5, c.y - d * 3)};
  GPathInfo info = {.num_points = 3, .points = pts};
  GPath *path = gpath_create(&info);
  graphics_context_set_fill_color(ctx, color);
  gpath_draw_filled(ctx, path);
  gpath_destroy(path);
}

static void prv_text(GContext *ctx, const char *text, const char *font, GRect box, GColor color) {
  graphics_context_set_text_color(ctx, color);
  graphics_draw_text(ctx, text, fonts_get_system_font(font), box, GTextOverflowModeWordWrap,
                     GTextAlignmentCenter, NULL);
}

static void prv_update_page(Layer *layer, GContext *ctx) {
  GRect b = layer_get_bounds(layer);
  int16_t w = b.size.w, h = b.size.h;
  GColor accent = PBL_IF_COLOR_ELSE(GColorChromeYellow, GColorWhite);
  int page = ((PageData *)layer_get_data(layer))->page;

  if (page < GTG_EXERCISE_COUNT) {
    int16_t size = w - 90;
    figure_draw(ctx, GRect((w - size) / 2, 8, size, size), page, s_elapsed);
    int16_t y = 8 + size + 2;
    prv_text(ctx, GTG_EXERCISES[page], FONT_KEY_GOTHIC_28_BOLD, GRect(0, y, w, 32), GColorWhite);
    prv_text(ctx, TIPS[page], FONT_KEY_GOTHIC_18, GRect(12, y + 30, w - 24, 44), GColorLightGray);
    static char status[32];
    int32_t reps = gtg_reps(page);
    if (reps) {
      snprintf(status, sizeof(status), "%d reps", (int)reps);
    } else {
      snprintf(status, sizeof(status), "test set");
    }
    prv_text(ctx, status, FONT_KEY_GOTHIC_18_BOLD, GRect(0, h - 26, w, 24), accent);
  } else {
#ifdef GTG_DEV
    static const char *const DEV_TITLES[] = {"Sensor test", "Fill demo data", "Clear history",
                                             "Store tour", "GIF frames"};
    static const char *const DEV_SUBS[] = {"record a set", "6 weeks of fake sets", "erase all days",
                                           "every screen for 20 s, for store shots",
                                           "nudge figure frame by frame"};
    int i = page - GTG_EXERCISE_COUNT;
    prv_text(ctx, "dev", FONT_KEY_GOTHIC_18, GRect(0, 40, w, 24), GColorDarkGray);
    prv_text(ctx, DEV_TITLES[i], FONT_KEY_GOTHIC_28_BOLD, GRect(0, 80, w, 34), GColorWhite);
    prv_text(ctx, DEV_SUBS[i], FONT_KEY_GOTHIC_18, GRect(0, 116, w, 24), GColorLightGray);
#endif
  }
}

static void prv_update_overlay(Layer *layer, GContext *ctx) {
  GRect b = layer_get_bounds(layer);
  int16_t w = b.size.w, h = b.size.h;
  GColor accent = PBL_IF_COLOR_ELSE(GColorChromeYellow, GColorWhite);

  // Page dots on the left, vertical like the slide.
  int16_t top = h / 2 - (PAGES - 1) * 5;
  for (int i = 0; i < PAGES; i++) {
    graphics_context_set_fill_color(ctx, i == s_page ? GColorWhite : GColorDarkGray);
    graphics_fill_circle(ctx, GPoint(5, top + i * 10), 2);
  }

  // Start button next to Select.
  graphics_context_set_fill_color(ctx, accent);
  GRect go = GRect(w - 18, h / 2 - 16, 18, 32);
  graphics_fill_rect(ctx, go, 8, GCornersLeft);
  GPoint pts[3] = {GPoint(w - 12, h / 2 - 6), GPoint(w - 12, h / 2 + 6), GPoint(w - 4, h / 2)};
  GPathInfo info = {.num_points = 3, .points = pts};
  GPath *path = gpath_create(&info);
  graphics_context_set_fill_color(ctx, GColorBlack);
  gpath_draw_filled(ctx, path);
  gpath_destroy(path);

  prv_triangle(ctx, GPoint(w - 10, 10), true, GColorDarkGray);
  prv_triangle(ctx, GPoint(w - 10, h - 10), false, GColorDarkGray);
}

// Slides the current page out and the next one in, same as the home views.
static void prv_go(int next, bool down) {
  if (s_anim) {
    animation_unschedule(s_anim);
    s_anim = NULL;
  }
  GRect full = layer_get_bounds(window_get_root_layer(s_window));
  int16_t h = full.size.h;
  Layer *out = s_pages[s_front];
  Layer *in = s_pages[1 - s_front];
  ((PageData *)layer_get_data(in))->page = next;
  layer_set_frame(in, GRect(0, down ? h : -h, full.size.w, h));
  layer_set_hidden(in, false);
  GRect out_to = GRect(0, down ? -h : h, full.size.w, h);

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

  s_front = 1 - s_front;
  s_page = next;
  s_elapsed = 0;
  layer_mark_dirty(s_overlay);
}

static void prv_up(ClickRecognizerRef recognizer, void *context) {
  prv_go((s_page + PAGES - 1) % PAGES, false);
}

static void prv_down(ClickRecognizerRef recognizer, void *context) {
  prv_go((s_page + 1) % PAGES, true);
}

#ifdef GTG_DEV
// Store tour: loads demo data, shows each screen for TOUR_STEP_MS so screenshots can be taken over
// the developer connection, then puts João's real data back.
#define TOUR_STEP_MS 20000
#define TOUR_STEPS 7
static AppTimer *s_tour_timer;
static int s_tour_step;
static int16_t s_saved_week[GTG_HISTORY_DAYS * GTG_EXERCISE_COUNT];
static int16_t s_saved_month[GTG_MONTH_DAYS];
static int16_t s_saved_today[GTG_EXERCISE_COUNT];
static int32_t s_saved_done;

static void prv_back_to_home(void) {
  Window *home = home_window_get();
  while (window_stack_get_top_window() && window_stack_get_top_window() != home) {
    window_stack_pop(false);
  }
}

static void prv_tour_step(void *data) {
  s_tour_timer = NULL;
  prv_back_to_home();
  APP_LOG(APP_LOG_LEVEL_INFO, "TOUR,%d", s_tour_step);
  switch (s_tour_step) {
    case 0: home_window_set_view(0); break;
    case 1: home_window_set_view(1); break;
    case 2: home_window_set_view(2); break;
    case 3: home_window_set_view(0); choose_window_push_page(0); break;
    case 4: prompt_window_push_demo(0); break;
    case 5: prompt_window_push_demo(1); break;
    case 6: prompt_window_push_demo(2); break;
    default:
      persist_write_data(GTG_KEY_WEEK_EX, s_saved_week, sizeof(s_saved_week));
      persist_write_data(GTG_KEY_MONTH_TOTAL, s_saved_month, sizeof(s_saved_month));
      persist_write_data(GTG_KEY_TODAY_EX, s_saved_today, sizeof(s_saved_today));
      persist_write_int(GTG_KEY_DONE_TODAY, s_saved_done);
      home_window_set_view(0);
      vibes_double_pulse();
      return;
  }
  s_tour_step++;
  s_tour_timer = app_timer_register(TOUR_STEP_MS, prv_tour_step, NULL);
}

// GIF frames: the nudge screen with the push-up figure frozen at GIF_FRAMES points of one
// move, GIF_STEP_MS each, logged as FRAME,<k> so a screenshot can be taken of each.
#define GIF_FRAMES 12
#define GIF_PERIOD_MS 1600
#define GIF_STEP_MS 7000
static int s_gif_frame;

static void prv_gif_step(void *data) {
  if (s_gif_frame >= GIF_FRAMES) {
    prv_back_to_home();
    vibes_double_pulse();
    return;
  }
  prompt_window_demo_frame(s_gif_frame * GIF_PERIOD_MS / GIF_FRAMES);
  APP_LOG(APP_LOG_LEVEL_INFO, "FRAME,%d", s_gif_frame);
  s_gif_frame++;
  app_timer_register(GIF_STEP_MS, prv_gif_step, NULL);
}

static void prv_start_gif(void) {
  prv_back_to_home();
  prompt_window_push_demo(0);
  s_gif_frame = 0;
  app_timer_register(1000, prv_gif_step, NULL);
}

static void prv_start_tour(void) {
  gtg_read_array(GTG_KEY_WEEK_EX, s_saved_week, GTG_HISTORY_DAYS * GTG_EXERCISE_COUNT);
  gtg_read_array(GTG_KEY_MONTH_TOTAL, s_saved_month, GTG_MONTH_DAYS);
  gtg_read_array(GTG_KEY_TODAY_EX, s_saved_today, GTG_EXERCISE_COUNT);
  s_saved_done = gtg_read(GTG_KEY_DONE_TODAY, 0);
  prv_fill_demo();
  s_tour_step = 0;
  s_tour_timer = app_timer_register(500, prv_tour_step, NULL);
}
#endif

static void prv_select(ClickRecognizerRef recognizer, void *context) {
  if (s_page < GTG_EXERCISE_COUNT) {
    prompt_window_push_exercise(s_page);
    return;
  }
#ifdef GTG_DEV
  int i = s_page - GTG_EXERCISE_COUNT;
  if (i == 0) {
    calib_window_push();
  } else if (i == 1) {
    prv_fill_demo();
    window_stack_remove(s_window, true);
  } else if (i == 2) {
    prv_clear_history();
    window_stack_remove(s_window, true);
  } else if (i == 3) {
    prv_start_tour();
  } else {
    prv_start_gif();
  }
#endif
}

static void prv_click_config(void *context) {
  window_single_click_subscribe(BUTTON_ID_UP, prv_up);
  window_single_click_subscribe(BUTTON_ID_DOWN, prv_down);
  window_single_click_subscribe(BUTTON_ID_SELECT, prv_select);
}

static void prv_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  GRect full = layer_get_bounds(root);
  for (int i = 0; i < 2; i++) {
    s_pages[i] = layer_create_with_data(full, sizeof(PageData));
    ((PageData *)layer_get_data(s_pages[i]))->page = s_page;
    layer_set_update_proc(s_pages[i], prv_update_page);
    layer_set_hidden(s_pages[i], i != 0);
    layer_add_child(root, s_pages[i]);
  }
  s_front = 0;
  s_overlay = layer_create(full);
  layer_set_update_proc(s_overlay, prv_update_overlay);
  layer_add_child(root, s_overlay);
  s_elapsed = 0;
  s_timer = app_timer_register(FRAME_MS, prv_frame, NULL);
}

static void prv_appear(Window *window) {
  if (!s_timer) {
    s_timer = app_timer_register(FRAME_MS, prv_frame, NULL);
  }
}

static void prv_disappear(Window *window) {
  if (s_timer) {
    app_timer_cancel(s_timer);
    s_timer = NULL;
  }
}

static void prv_unload(Window *window) {
  if (s_timer) {
    app_timer_cancel(s_timer);
    s_timer = NULL;
  }
  if (s_anim) {
    animation_unschedule(s_anim);
    s_anim = NULL;
  }
  layer_destroy(s_pages[0]);
  layer_destroy(s_pages[1]);
  layer_destroy(s_overlay);
  window_destroy(s_window);
  s_window = NULL;
}

static void prv_push_at(int page);

void choose_window_push(void) {
  prv_push_at(gtg_next_exercise());
}

#ifdef GTG_DEV
void choose_window_push_page(int page) {
  prv_push_at(page);
}
#endif

static void prv_push_at(int page) {
  s_page = page;
  s_window = window_create();
  window_set_background_color(s_window, GColorBlack);
  window_set_click_config_provider(s_window, prv_click_config);
  window_set_window_handlers(s_window, (WindowHandlers){
      .load = prv_load,
      .appear = prv_appear,
      .disappear = prv_disappear,
      .unload = prv_unload,
  });
  window_stack_push(s_window, true);
}
