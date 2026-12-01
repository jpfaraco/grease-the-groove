#include "windows.h"
#include "figure.h"
#include "gtg_shared.h"

static const char *const TIPS[GTG_EXERCISE_COUNT] = {
  "Body straight, chest down to the floor",
  "Hips back, thighs down to parallel",
  "Knees bent, curl up to your knees",
  "Hang from a bar, chin over it",
  "Hands on a chair behind you, bend the elbows and push up",
};

#define FRAME_MS 50

static Window *s_window;
static Layer *s_canvas;
static AppTimer *s_timer;
static int s_exercise;
static uint32_t s_elapsed;

static void prv_frame(void *data) {
  s_elapsed += FRAME_MS;
  layer_mark_dirty(s_canvas);
  s_timer = app_timer_register(FRAME_MS, prv_frame, NULL);
}

static void prv_triangle(GContext *ctx, GPoint c, bool up, GColor color) {
  int16_t d = up ? -1 : 1;
  GPoint pts[3] = {GPoint(c.x, c.y + d * 5), GPoint(c.x - 6, c.y - d * 4), GPoint(c.x + 6, c.y - d * 4)};
  GPathInfo info = {.num_points = 3, .points = pts};
  GPath *path = gpath_create(&info);
  graphics_context_set_fill_color(ctx, color);
  gpath_draw_filled(ctx, path);
  gpath_destroy(path);
}

static void prv_update(Layer *layer, GContext *ctx) {
  GRect b = layer_get_bounds(layer);
  int16_t w = b.size.w;
  int16_t size = w - 90;
  bool on = gtg_enabled() & (1 << s_exercise);
  figure_draw(ctx, GRect((w - size) / 2, 8, size, size), s_exercise, s_elapsed);

  int16_t y = 8 + size + 4;
  graphics_context_set_text_color(ctx, GColorWhite);
  graphics_draw_text(ctx, GTG_EXERCISES[s_exercise], fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD),
                     GRect(0, y, w, 32), GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
  graphics_context_set_text_color(ctx, GColorLightGray);
  graphics_draw_text(ctx, TIPS[s_exercise], fonts_get_system_font(FONT_KEY_GOTHIC_18),
                     GRect(8, y + 30, w - 16, 44), GTextOverflowModeWordWrap, GTextAlignmentCenter, NULL);

  GColor accent = PBL_IF_COLOR_ELSE(GColorChromeYellow, GColorWhite);
  if (on) {
    static char status[32];
    int32_t reps = gtg_reps(s_exercise);
    if (reps) {
      snprintf(status, sizeof(status), "%d reps per set", (int)reps);
    } else {
      snprintf(status, sizeof(status), "first set is a test");
    }
    graphics_context_set_text_color(ctx, accent);
    graphics_draw_text(ctx, status, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD),
                       GRect(0, b.size.h - 26, w, 24), GTextOverflowModeFill, GTextAlignmentCenter,
                       NULL);
  }
  prv_triangle(ctx, GPoint(w - 10, 14), true, accent);
  prv_triangle(ctx, GPoint(w - 10, b.size.h - 14), false, accent);

  // Checkbox next to the select button: filled with a check mark when in the rotation.
  GRect box = GRect(w - 22, b.size.h / 2 - 9, 18, 18);
  graphics_context_set_stroke_color(ctx, accent);
  graphics_context_set_stroke_width(ctx, 2);
  if (on) {
    graphics_context_set_fill_color(ctx, accent);
    graphics_fill_rect(ctx, box, 3, GCornersAll);
    graphics_context_set_stroke_color(ctx, GColorBlack);
    graphics_context_set_stroke_width(ctx, 3);
    graphics_draw_line(ctx, GPoint(box.origin.x + 4, box.origin.y + 9),
                       GPoint(box.origin.x + 8, box.origin.y + 13));
    graphics_draw_line(ctx, GPoint(box.origin.x + 8, box.origin.y + 13),
                       GPoint(box.origin.x + 14, box.origin.y + 5));
  } else {
    graphics_draw_round_rect(ctx, box, 3);
  }
}

static void prv_up(ClickRecognizerRef recognizer, void *context) {
  s_exercise = (s_exercise + GTG_EXERCISE_COUNT - 1) % GTG_EXERCISE_COUNT;
  s_elapsed = 0;
  layer_mark_dirty(s_canvas);
}

static void prv_down(ClickRecognizerRef recognizer, void *context) {
  s_exercise = (s_exercise + 1) % GTG_EXERCISE_COUNT;
  s_elapsed = 0;
  layer_mark_dirty(s_canvas);
}

// Select adds or removes the exercise from the rotation. At least one stays on.
static void prv_select(ClickRecognizerRef recognizer, void *context) {
  int32_t mask = gtg_enabled() ^ (1 << s_exercise);
  if (mask == 0) {
    vibes_double_pulse();
    return;
  }
  persist_write_int(GTG_KEY_ENABLED, mask);
  phone_sync_push();
  vibes_short_pulse();
  layer_mark_dirty(s_canvas);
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
  s_elapsed = 0;
  s_timer = app_timer_register(FRAME_MS, prv_frame, NULL);
}

static void prv_unload(Window *window) {
  if (s_timer) {
    app_timer_cancel(s_timer);
    s_timer = NULL;
  }
  layer_destroy(s_canvas);
  window_destroy(s_window);
  s_window = NULL;
}

void exercise_window_push(void) {
  s_exercise = gtg_next_exercise();
  s_window = window_create();
  window_set_background_color(s_window, GColorBlack);
  window_set_click_config_provider(s_window, prv_click_config);
  window_set_window_handlers(s_window, (WindowHandlers){
      .load = prv_load,
      .unload = prv_unload,
  });
  window_stack_push(s_window, true);
}
