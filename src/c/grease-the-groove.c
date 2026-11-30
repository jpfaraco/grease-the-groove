#include <pebble.h>
#include "gtg_shared.h"
#include "windows.h"

int main(void) {
  time_t now = time(NULL);
  gtg_roll_day(now);
  gtg_roll_week(now);

  if (!app_worker_is_running()) {
    app_worker_launch();
  }

  phone_sync_init();

  if (launch_reason() == APP_LAUNCH_WORKER || gtg_read(GTG_KEY_PENDING, 0)) {
    prompt_window_push();
  } else {
    home_window_push();
  }

  app_event_loop();
  persist_write_int(GTG_KEY_PENDING, 0);
}
