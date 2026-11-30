#pragma once
#include <pebble.h>

void prompt_window_push(void);
void home_window_push(void);
void settings_window_push(void);

typedef enum { PICKER_PLAIN, PICKER_HOUR, PICKER_MINUTES } PickerFormat;

void picker_window_push(const char *title, uint32_t key, int32_t min, int32_t max, int32_t step,
                        PickerFormat format);
