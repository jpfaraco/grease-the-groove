#pragma once

// Shared between the foreground app (src/c) and the background worker (worker_src/c).
// Both tasks read and write the same persistent storage.

#define GTG_START_HOUR 9
#define GTG_END_HOUR 19
#define GTG_SIT_MINUTES 45
#define GTG_SIT_MAX_STEPS 30
#define GTG_MAX_PROMPTS_PER_DAY 6
#define GTG_MIN_GAP_MINUTES 60
#define GTG_DEFAULT_REPS 5
#define GTG_MAX_REPS 50
#define GTG_PROMPT_TIMEOUT_MS (2 * 60 * 1000)

enum {
  GTG_KEY_REPS = 1,
  GTG_KEY_DAY = 2,
  GTG_KEY_DONE_TODAY = 3,
  GTG_KEY_PROMPTS_TODAY = 4,
  GTG_KEY_LAST_PROMPT = 5,
  GTG_KEY_PENDING = 6,
  GTG_KEY_WEEK = 7,
  GTG_KEY_WEEK_DONE = 8,
  GTG_KEY_WEEK_PROMPTS = 9,
};

static inline int32_t gtg_read(uint32_t key, int32_t fallback) {
  return persist_exists(key) ? persist_read_int(key) : fallback;
}

static inline int32_t gtg_day_key(time_t now) {
  struct tm *t = localtime(&now);
  return (t->tm_year + 1900) * 1000 + t->tm_yday;
}

// Weeks start on Monday. The Unix epoch was a Thursday, so shift by 3 days.
static inline int32_t gtg_week_key(time_t now) {
  return (int32_t)((now / 86400 + 3) / 7);
}

// Resets the daily counters when the day changes.
static inline void gtg_roll_day(time_t now) {
  int32_t today = gtg_day_key(now);
  if (gtg_read(GTG_KEY_DAY, 0) != today) {
    persist_write_int(GTG_KEY_DAY, today);
    persist_write_int(GTG_KEY_DONE_TODAY, 0);
    persist_write_int(GTG_KEY_PROMPTS_TODAY, 0);
    persist_write_int(GTG_KEY_PENDING, 0);
  }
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
    int32_t reps = gtg_read(GTG_KEY_REPS, GTG_DEFAULT_REPS);
    if (prompts > 0 && done * 2 > prompts && reps < GTG_MAX_REPS) {
      persist_write_int(GTG_KEY_REPS, reps + 1);
    }
  }
  persist_write_int(GTG_KEY_WEEK, week);
  persist_write_int(GTG_KEY_WEEK_DONE, 0);
  persist_write_int(GTG_KEY_WEEK_PROMPTS, 0);
}
