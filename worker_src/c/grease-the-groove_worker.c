#include <pebble_worker.h>
#include "../../src/c/gtg_shared.h"

#ifdef GTG_DEV
#define WLOG(...) APP_LOG(APP_LOG_LEVEL_INFO, __VA_ARGS__)
#else
#define WLOG(...)
#endif

// Steps come from the per-minute history. health_service_sum spreads the day's total evenly over
// any range shorter than a day, so after a morning walk it never showed 45 quiet minutes.
static bool prv_sitting(time_t now) {
  static HealthMinuteData data[30];
  time_t window_start = now - gtg_setting(GTG_KEY_SIT_MINUTES) * 60;
  int steps = 0, valid = 0;
  for (time_t from = window_start; from < now;) {
    time_t start = from, end = from + 30 * 60 < now ? from + 30 * 60 : now;
    uint32_t n = health_service_get_minute_history(data, 30, &start, &end);
    for (uint32_t i = 0; i < n; i++) {
      if (!data[i].is_invalid) {
        steps += data[i].steps;
        valid++;
      }
    }
    from = end > from ? end : from + 30 * 60;
  }
  int minutes = (int)((now - window_start) / 60);
  WLOG("sit steps=%d valid=%d/%d", steps, valid, minutes);
  // No data for most of the window (watch off the wrist or charging) is not sitting.
  return valid * 2 >= minutes && steps <= GTG_SIT_MAX_STEPS;
}

static void prv_tick(struct tm *tick_time, TimeUnits units_changed) {
  time_t now = time(NULL);
  gtg_roll_day(now);
  gtg_roll_week(now);

  WLOG("tick h=%d paused=%d pending=%d prompts=%d/%d since=%d gap=%d hours=%d-%d",
       tick_time->tm_hour, (int)gtg_read(GTG_KEY_PAUSED, 0), (int)gtg_read(GTG_KEY_PENDING, 0),
       (int)gtg_read(GTG_KEY_PROMPTS_TODAY, 0), (int)gtg_setting(GTG_KEY_MAX_PER_DAY),
       (int)(now - gtg_read(GTG_KEY_LAST_PROMPT, 0)), (int)gtg_setting(GTG_KEY_GAP_MINUTES),
       (int)gtg_setting(GTG_KEY_START_HOUR), (int)gtg_setting(GTG_KEY_END_HOUR));
  if (gtg_read(GTG_KEY_PAUSED, 0)) {
    return;
  }
  if (tick_time->tm_hour < gtg_setting(GTG_KEY_START_HOUR) ||
      tick_time->tm_hour >= gtg_setting(GTG_KEY_END_HOUR)) {
    return;
  }
  if (gtg_read(GTG_KEY_PENDING, 0)) {
    return;
  }
  int32_t prompts = gtg_read(GTG_KEY_PROMPTS_TODAY, 0);
  if (prompts >= gtg_setting(GTG_KEY_MAX_PER_DAY)) {
    return;
  }
  if (now - gtg_read(GTG_KEY_LAST_PROMPT, 0) < gtg_setting(GTG_KEY_GAP_MINUTES) * 60) {
    return;
  }
  if (health_service_peek_current_activities() & HealthActivitySleep) {
    WLOG("sleeping");
    return;
  }
  if (!prv_sitting(now)) {
    return;
  }

  persist_write_int(GTG_KEY_LAST_PROMPT, (int32_t)now);
  persist_write_int(GTG_KEY_PROMPTS_TODAY, prompts + 1);
  persist_write_int(GTG_KEY_WEEK_PROMPTS, gtg_read(GTG_KEY_WEEK_PROMPTS, 0) + 1);
  persist_write_int(GTG_KEY_PENDING, 1);
  WLOG("nudge");
  worker_launch_app();
}

int main(void) {
  tick_timer_service_subscribe(MINUTE_UNIT, prv_tick);
  worker_event_loop();
  tick_timer_service_unsubscribe();
}
