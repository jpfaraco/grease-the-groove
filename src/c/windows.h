#pragma once
#include <pebble.h>

// Settings live only on the phone (Clay page in src/pkjs). The watch shows progress and lets
// João start a set; nudges come from the worker.

void prompt_window_push(void);
void prompt_window_push_exercise(int exercise);
void home_window_push(void);
void home_window_refresh(void);
void choose_window_push(void);
void calib_window_push(void);
#ifdef GTG_DEV
void prompt_window_push_demo(int stage);
void prompt_window_demo_frame(int32_t ms);
void home_window_set_view(int view);
Window *home_window_get(void);
void choose_window_push_page(int page);
#endif
void phone_sync_init(void);
void phone_sync_backup(void);
