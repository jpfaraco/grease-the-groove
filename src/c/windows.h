#pragma once
#include <pebble.h>

void prompt_window_push(void);
void prompt_window_push_exercise(int exercise);
void choose_window_push(void);
void home_window_push(void);
void settings_window_push(void);
void calib_window_push(void);
void exercise_window_push(void);
void home_window_refresh(void);
void settings_window_refresh(void);
void phone_sync_init(void);
void phone_sync_push(void);

typedef enum { PICKER_PLAIN, PICKER_HOUR, PICKER_MINUTES } PickerFormat;

void picker_window_push(const char *title, uint32_t key, int32_t min, int32_t max, int32_t step,
                        PickerFormat format);
