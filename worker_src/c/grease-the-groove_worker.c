#include <pebble_worker.h>
#include "../../src/c/gtg_shared.h"

static bool prv_sitting(time_t now) {
  time_t start = now - gtg_setting(GTG_KEY_SIT_MINUTES) * 60;
  HealthServiceAccessibilityMask mask =
      health_service_metric_accessible(HealthMetricStepCount, start, now);
  if (!(mask & HealthServiceAccessibilityMaskAvailable)) {
    return false;
  }
  return health_service_sum(HealthMetricStepCount, start, now) <= GTG_SIT_MAX_STEPS;
}

static void prv_tick(struct tm *tick_time, TimeUnits units_changed) {
  time_t now = time(NULL);
  gtg_roll_day(now);
  gtg_roll_week(now);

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
    return;
  }
  if (!prv_sitting(now)) {
    return;
  }

  persist_write_int(GTG_KEY_LAST_PROMPT, (int32_t)now);
  persist_write_int(GTG_KEY_PROMPTS_TODAY, prompts + 1);
  persist_write_int(GTG_KEY_WEEK_PROMPTS, gtg_read(GTG_KEY_WEEK_PROMPTS, 0) + 1);
  persist_write_int(GTG_KEY_PENDING, 1);
  worker_launch_app();
}

int main(void) {
  tick_timer_service_subscribe(MINUTE_UNIT, prv_tick);
  worker_event_loop();
  tick_timer_service_unsubscribe();
}
