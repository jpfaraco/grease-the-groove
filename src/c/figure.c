#include "figure.h"
#include "gtg_shared.h"

// Stick figure poses in a 100 x 100 box, y down, floor at 95.
// Joints: head, neck (= shoulder), elbow, hand, hip, knee, foot. Pull-ups mirror the limbs
// around x = 50 for a front view, the rest are side views.
typedef struct {
  int8_t hx, hy, nx, ny, ex, ey, wx, wy, px, py, kx, ky, fx, fy;
} Pose;

typedef struct {
  Pose a;
  Pose b;
  bool mirror;
  int16_t period_ms;
} Move;

static const Move MOVES[GTG_EXERCISE_COUNT] = {
  // push-ups: plank up, chest down
  {{86, 52, 76, 58, 76, 75, 76, 92, 46, 74, 30, 83, 12, 92},
   {86, 74, 76, 81, 65, 86, 76, 92, 46, 84, 30, 88, 12, 92}, false, 1600},
  // squats: standing, hips back and down
  {{50, 15, 50, 26, 62, 30, 75, 30, 50, 55, 50, 75, 50, 95},
   {58, 33, 54, 43, 65, 46, 78, 46, 36, 67, 58, 70, 52, 95}, false, 2200},
  // sit-ups: lying, curled up to the knees
  {{14, 86, 25, 89, 36, 82, 30, 84, 50, 90, 66, 72, 80, 92},
   {60, 52, 56, 62, 62, 70, 57, 66, 50, 90, 66, 72, 80, 92}, false, 2200},
  // pull-ups: hanging, chin over the bar
  {{50, 29, 50, 38, 38, 25, 35, 12, 50, 65, 46, 80, 46, 95},
   {50, 7, 50, 17, 31, 22, 35, 12, 50, 44, 46, 59, 46, 74}, true, 2000},
  // dips: hands on a chair behind, lower by bending the elbows
  {{44, 29, 41, 39, 38, 50, 36, 60, 43, 62, 70, 64, 74, 93},
   {46, 42, 43, 52, 30, 49, 36, 60, 45, 75, 70, 70, 74, 93}, false, 2000},
};

static int16_t prv_mix(int8_t a, int8_t b, int32_t t) {
  return (int16_t)(a + (b - a) * t / TRIG_MAX_RATIO);
}

static GPoint prv_pt(GRect box, int16_t x, int16_t y) {
  return GPoint(box.origin.x + x * box.size.w / 100, box.origin.y + y * box.size.h / 100);
}

static void prv_line(GContext *ctx, GRect box, int16_t x1, int16_t y1, int16_t x2, int16_t y2,
                     bool mirror) {
  graphics_draw_line(ctx, prv_pt(box, x1, y1), prv_pt(box, x2, y2));
  if (mirror) {
    graphics_draw_line(ctx, prv_pt(box, 100 - x1, y1), prv_pt(box, 100 - x2, y2));
  }
}

static void prv_props(GContext *ctx, GRect box, int exercise) {
  graphics_context_set_stroke_color(ctx, GColorDarkGray);
  graphics_context_set_stroke_width(ctx, 3);
  if (exercise == 3) {
    graphics_draw_line(ctx, prv_pt(box, 15, 11), prv_pt(box, 85, 11));
    return;
  }
  if (exercise == 4) {
    graphics_draw_line(ctx, prv_pt(box, 14, 61), prv_pt(box, 37, 61));
    graphics_draw_line(ctx, prv_pt(box, 16, 61), prv_pt(box, 16, 95));
    graphics_draw_line(ctx, prv_pt(box, 35, 61), prv_pt(box, 35, 95));
    graphics_draw_line(ctx, prv_pt(box, 16, 61), prv_pt(box, 16, 30));
  }
  graphics_draw_line(ctx, prv_pt(box, 0, 97), prv_pt(box, 100, 97));
}

void figure_draw(GContext *ctx, GRect box, int exercise, uint32_t elapsed_ms) {
  if (exercise < 0 || exercise >= GTG_EXERCISE_COUNT) {
    exercise = 0;
  }
  const Move *m = &MOVES[exercise];
  int32_t angle = (int32_t)((elapsed_ms % m->period_ms) * TRIG_MAX_ANGLE / m->period_ms);
  int32_t t = (TRIG_MAX_RATIO - cos_lookup(angle)) / 2;
  const Pose *a = &m->a;
  const Pose *b = &m->b;

  int16_t hx = prv_mix(a->hx, b->hx, t), hy = prv_mix(a->hy, b->hy, t);
  int16_t nx = prv_mix(a->nx, b->nx, t), ny = prv_mix(a->ny, b->ny, t);
  int16_t ex = prv_mix(a->ex, b->ex, t), ey = prv_mix(a->ey, b->ey, t);
  int16_t wx = prv_mix(a->wx, b->wx, t), wy = prv_mix(a->wy, b->wy, t);
  int16_t px = prv_mix(a->px, b->px, t), py = prv_mix(a->py, b->py, t);
  int16_t kx = prv_mix(a->kx, b->kx, t), ky = prv_mix(a->ky, b->ky, t);
  int16_t fx = prv_mix(a->fx, b->fx, t), fy = prv_mix(a->fy, b->fy, t);

  prv_props(ctx, box, exercise);

  graphics_context_set_stroke_color(ctx, GColorWhite);
  graphics_context_set_stroke_width(ctx, 5);
  prv_line(ctx, box, nx, ny, px, py, false);
  prv_line(ctx, box, nx, ny, ex, ey, m->mirror);
  prv_line(ctx, box, ex, ey, wx, wy, m->mirror);
  prv_line(ctx, box, px, py, kx, ky, m->mirror);
  prv_line(ctx, box, kx, ky, fx, fy, m->mirror);

  graphics_context_set_fill_color(ctx, PBL_IF_COLOR_ELSE(GColorChromeYellow, GColorWhite));
  graphics_fill_circle(ctx, prv_pt(box, hx, hy), box.size.w / 14);
}
