#pragma once

// Shared between the foreground app (src/c) and the background worker (worker_src/c).
// Both tasks read and write the same persistent storage.

#define GTG_MAX_REPS 50
#define GTG_SIT_MAX_STEPS 30
#define GTG_PROMPT_TIMEOUT_MS (2 * 60 * 1000)
#define GTG_HISTORY_DAYS 7
#define GTG_MONTH_DAYS 42  // six weeks for the month grid

enum {
  GTG_KEY_REPS = 1,
  GTG_KEY_DAY_OLD = 2,  // v0.1 day key (year * 1000 + yday), only read for migration
  GTG_KEY_DONE_TODAY = 3,
  GTG_KEY_PROMPTS_TODAY = 4,
  GTG_KEY_LAST_PROMPT = 5,
  GTG_KEY_PENDING = 6,
  GTG_KEY_WEEK = 7,
  GTG_KEY_WEEK_DONE = 8,
  GTG_KEY_WEEK_PROMPTS = 9,
  GTG_KEY_DAY = 10,
  GTG_KEY_HISTORY = 11,
  GTG_KEY_REPS_TODAY = 12,
  GTG_KEY_TODAY_EX = 13,      // int16[5]: reps today per exercise
  GTG_KEY_WEEK_EX = 14,       // int16[7][5]: reps per exercise, [0] = yesterday
  GTG_KEY_MONTH_TOTAL = 15,   // int16[42]: total reps per day, [0] = yesterday
  GTG_KEY_PAUSED = 20,
  GTG_KEY_EXERCISE = 21,
  GTG_KEY_START_HOUR = 22,
  GTG_KEY_END_HOUR = 23,
  GTG_KEY_SIT_MINUTES = 24,
  GTG_KEY_MAX_PER_DAY = 25,
  GTG_KEY_GAP_MINUTES = 26,
  GTG_KEY_ENABLED = 27,       // bitmask of exercises in the rotation
  GTG_KEY_NEXT_EXERCISE = 28,
  GTG_KEY_REPS_BASE = 30,     // + exercise index: reps per set for that exercise
  GTG_KEY_EASY_BASE = 40,     // + exercise index: easy sets in a row
  GTG_KEY_HAS_DATA = 50,      // set after the first set or a restore: storage is not fresh
};

static const char *const GTG_EXERCISES[] = {"push-ups", "squats", "sit-ups", "pull-ups", "dips"};
#define GTG_EXERCISE_COUNT 5

static inline int32_t gtg_read(uint32_t key, int32_t fallback) {
  return persist_exists(key) ? persist_read_int(key) : fallback;
}

static inline int32_t gtg_setting(uint32_t key) {
  switch (key) {
    case GTG_KEY_REPS: return gtg_read(key, 5);
    case GTG_KEY_START_HOUR: return gtg_read(key, 9);
    case GTG_KEY_END_HOUR: return gtg_read(key, 19);
    case GTG_KEY_SIT_MINUTES: return gtg_read(key, 45);
    case GTG_KEY_MAX_PER_DAY: return gtg_read(key, 6);
    case GTG_KEY_GAP_MINUTES: return gtg_read(key, 60);
    default: return gtg_read(key, 0);
  }
}

#define GTG_DEFAULT_ENABLED 0x03

// Reps per set for an exercise, or 0 while it has not been tested yet. The first nudge for an
// untested exercise is a test set (as many clean reps as possible) and sets become half of it.
static inline int32_t gtg_reps(int exercise) {
  return gtg_read(GTG_KEY_REPS_BASE + exercise, 0);
}

static inline int32_t gtg_enabled(void) {
  int32_t mask = gtg_read(GTG_KEY_ENABLED, GTG_DEFAULT_ENABLED) & ((1 << GTG_EXERCISE_COUNT) - 1);
  return mask ? mask : GTG_DEFAULT_ENABLED;
}

// The exercise the next nudge asks for: the stored one if still enabled, else the next enabled.
static inline int gtg_next_exercise(void) {
  int32_t mask = gtg_enabled();
  int32_t i = gtg_read(GTG_KEY_NEXT_EXERCISE, 0);
  for (int step = 0; step < GTG_EXERCISE_COUNT; step++) {
    int e = (int)((i + step) % GTG_EXERCISE_COUNT);
    if (mask & (1 << e)) {
      return e;
    }
  }
  return 0;
}

static inline void gtg_advance_exercise(void) {
  int32_t mask = gtg_enabled();
  int cur = gtg_next_exercise();
  for (int step = 1; step <= GTG_EXERCISE_COUNT; step++) {
    int e = (cur + step) % GTG_EXERCISE_COUNT;
    if (mask & (1 << e)) {
      persist_write_int(GTG_KEY_NEXT_EXERCISE, e);
      return;
    }
  }
}

static inline const char *gtg_exercise_name(void) {
  return GTG_EXERCISES[gtg_next_exercise()];
}

// Local day number. Valid from 1970 to 2099.
static inline int32_t gtg_day_num(time_t now) {
  struct tm *t = localtime(&now);
  int32_t y = t->tm_year + 1900;
  return (y - 1970) * 365 + (y - 1969) / 4 + t->tm_yday;
}

// Weeks start on Monday. Day 0 (1970-01-01) was a Thursday, so shift by 3 days.
static inline int32_t gtg_week_key(time_t now) {
  return (gtg_day_num(now) + 3) / 7;
}

// history[i] = sets done on day (today - 1 - i).
static inline void gtg_read_history(int16_t history[GTG_HISTORY_DAYS]) {
  memset(history, 0, sizeof(int16_t) * GTG_HISTORY_DAYS);
  if (persist_exists(GTG_KEY_HISTORY)) {
    persist_read_data(GTG_KEY_HISTORY, history, sizeof(int16_t) * GTG_HISTORY_DAYS);
  }
}

static inline void gtg_read_array(uint32_t key, int16_t *out, int count) {
  memset(out, 0, sizeof(int16_t) * count);
  if (persist_exists(key)) {
    persist_read_data(key, out, sizeof(int16_t) * count);
  }
}

static inline void gtg_add_reps(int exercise, int reps) {
  int16_t today[GTG_EXERCISE_COUNT];
  gtg_read_array(GTG_KEY_TODAY_EX, today, GTG_EXERCISE_COUNT);
  today[exercise] += reps;
  persist_write_data(GTG_KEY_TODAY_EX, today, sizeof(today));
}

// Shifts a per-day array (rows of `stride` values, row 0 = yesterday) by `gap` days and puts
// `yesterday` (stride values, the day that just ended) at row gap - 1.
static inline void gtg_shift_days(uint32_t key, int days, int stride, int gap,
                                  const int16_t *ended) {
  static int16_t buf[GTG_MONTH_DAYS * 1 > GTG_HISTORY_DAYS * GTG_EXERCISE_COUNT
                         ? GTG_MONTH_DAYS
                         : GTG_HISTORY_DAYS * GTG_EXERCISE_COUNT];
  int n = days * stride;
  gtg_read_array(key, buf, n);
  for (int i = n - 1; i >= 0; i--) {
    buf[i] = i - gap * stride >= 0 ? buf[i - gap * stride] : 0;
  }
  if (ended && gap - 1 < days) {
    memcpy(&buf[(gap - 1) * stride], ended, sizeof(int16_t) * stride);
  }
  persist_write_data(key, buf, sizeof(int16_t) * n);
}

// Moves today's count into the history and resets the daily counters when the day changes.
static inline void gtg_roll_day(time_t now) {
  int32_t today = gtg_day_num(now);
  if (!persist_exists(GTG_KEY_DAY)) {
    struct tm *t = localtime(&now);
    int32_t old_today = (t->tm_year + 1900) * 1000 + t->tm_yday;
    if (gtg_read(GTG_KEY_DAY_OLD, 0) == old_today) {
      persist_write_int(GTG_KEY_DAY, today);
      return;
    }
  }
  int32_t last = gtg_read(GTG_KEY_DAY, today - 1);
  if (last == today) {
    return;
  }
  int32_t gap = today - last;
  int16_t old[GTG_HISTORY_DAYS];
  int16_t shifted[GTG_HISTORY_DAYS];
  gtg_read_history(old);
  for (int i = 0; i < GTG_HISTORY_DAYS; i++) {
    shifted[i] = (gap > 0 && i - gap >= 0) ? old[i - gap] : 0;
  }
  if (persist_exists(GTG_KEY_DAY) && gap > 0 && gap - 1 < GTG_HISTORY_DAYS) {
    shifted[gap - 1] = (int16_t)gtg_read(GTG_KEY_DONE_TODAY, 0);
  }
  persist_write_data(GTG_KEY_HISTORY, shifted, sizeof(shifted));
  if (gap > 0) {
    int16_t ended[GTG_EXERCISE_COUNT];
    gtg_read_array(GTG_KEY_TODAY_EX, ended, GTG_EXERCISE_COUNT);
    int16_t total = 0;
    for (int i = 0; i < GTG_EXERCISE_COUNT; i++) {
      total += ended[i];
    }
    bool had_day = persist_exists(GTG_KEY_DAY);
    gtg_shift_days(GTG_KEY_WEEK_EX, GTG_HISTORY_DAYS, GTG_EXERCISE_COUNT, gap, had_day ? ended : NULL);
    gtg_shift_days(GTG_KEY_MONTH_TOTAL, GTG_MONTH_DAYS, 1, gap, had_day ? &total : NULL);
    memset(ended, 0, sizeof(ended));
    persist_write_data(GTG_KEY_TODAY_EX, ended, sizeof(ended));
  }
  persist_write_int(GTG_KEY_DAY, today);
  persist_write_int(GTG_KEY_DONE_TODAY, 0);
  persist_write_int(GTG_KEY_REPS_TODAY, 0);
  persist_write_int(GTG_KEY_PROMPTS_TODAY, 0);
  persist_write_int(GTG_KEY_PENDING, 0);
}

// Resets the weekly counters when the week changes. Reps are adjusted per set by the pace the
// watch sees (see prompt_window.c), not per week.
static inline void gtg_roll_week(time_t now) {
  int32_t week = gtg_week_key(now);
  if (gtg_read(GTG_KEY_WEEK, -1) == week) {
    return;
  }
  persist_write_int(GTG_KEY_WEEK, week);
  persist_write_int(GTG_KEY_WEEK_DONE, 0);
  persist_write_int(GTG_KEY_WEEK_PROMPTS, 0);
}
