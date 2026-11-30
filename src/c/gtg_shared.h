#pragma once

// Shared between the foreground app (src/c) and the background worker (worker_src/c).
// Both tasks read and write the same persistent storage.

#define GTG_MAX_REPS 50
#define GTG_SIT_MAX_STEPS 30
#define GTG_PROMPT_TIMEOUT_MS (2 * 60 * 1000)
#define GTG_HISTORY_DAYS 7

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
  GTG_KEY_PAUSED = 20,
  GTG_KEY_EXERCISE = 21,
  GTG_KEY_START_HOUR = 22,
  GTG_KEY_END_HOUR = 23,
  GTG_KEY_SIT_MINUTES = 24,
  GTG_KEY_MAX_PER_DAY = 25,
  GTG_KEY_GAP_MINUTES = 26,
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

static inline const char *gtg_exercise_name(void) {
  int32_t i = gtg_read(GTG_KEY_EXERCISE, 0);
  return GTG_EXERCISES[(i >= 0 && i < GTG_EXERCISE_COUNT) ? i : 0];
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
  persist_write_int(GTG_KEY_DAY, today);
  persist_write_int(GTG_KEY_DONE_TODAY, 0);
  persist_write_int(GTG_KEY_REPS_TODAY, 0);
  persist_write_int(GTG_KEY_PROMPTS_TODAY, 0);
  persist_write_int(GTG_KEY_PENDING, 0);
}

// At the start of a new week, adds one rep if most of last week's prompts were done.
static inline void gtg_roll_week(time_t now) {
  int32_t week = gtg_week_key(now);
  int32_t stored = gtg_read(GTG_KEY_WEEK, -1);
  if (stored == week) {
    return;
  }
  if (stored != -1) {
    int32_t done = gtg_read(GTG_KEY_WEEK_DONE, 0);
    int32_t prompts = gtg_read(GTG_KEY_WEEK_PROMPTS, 0);
    int32_t reps = gtg_setting(GTG_KEY_REPS);
    if (prompts > 0 && done * 2 > prompts && reps < GTG_MAX_REPS) {
      persist_write_int(GTG_KEY_REPS, reps + 1);
    }
  }
  persist_write_int(GTG_KEY_WEEK, week);
  persist_write_int(GTG_KEY_WEEK_DONE, 0);
  persist_write_int(GTG_KEY_WEEK_PROMPTS, 0);
}
