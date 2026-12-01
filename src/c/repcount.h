#pragma once
#include <stdint.h>
#include <stdbool.h>

// Rep counter for wrist accelerometer data at 25 Hz.
// Plain C with no Pebble dependencies, so it can be tested on a computer with recorded sets
// (tools/repcount_test.c).
//
// While the set runs, a light streaming counter gives a live count and tells when the movement
// stopped. At the end, repcount_result() runs a batch pass over the stored samples.
// repcount_final() is what the app records: the live count João saw when the set ended, with pace
// (slowdown, median interval) from the batch pass. Saving a recount that differs from the screen
// confused him twice (squats 12 shown, 17 saved; sit-ups 8 shown, 6 saved).

#define RC_CANDS 4
#define RC_MAX_PEAKS 80
#define RC_MAX_SAMPLES 3750  // 150 s at 25 Hz

typedef struct {
  // streaming
  float base[RC_CANDS];
  float smooth[RC_CANDS];
  float dev[RC_CANDS];
  int8_t state[RC_CANDS];
  uint16_t live[RC_CANDS];
  uint32_t last_peak_ms[RC_CANDS];
  uint32_t first_ms;
  uint32_t last_any_peak_ms;
  // batch
  int16_t buf[RC_MAX_SAMPLES][3];
  uint16_t n;
} RepCounter;

typedef struct {
  int reps;
  int slowdown_pct;  // pace of the last third of reps vs the first third, 100 = same
  int median_interval_ms;
} RepResult;

void repcount_init(RepCounter *rc);
void repcount_add(RepCounter *rc, int16_t x, int16_t y, int16_t z, uint32_t t_ms);
int repcount_live(const RepCounter *rc);
uint32_t repcount_idle_ms(const RepCounter *rc, uint32_t now_ms);
RepResult repcount_result(const RepCounter *rc);
RepResult repcount_final(const RepCounter *rc);
