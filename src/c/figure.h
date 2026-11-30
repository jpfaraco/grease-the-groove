#pragma once
#include <pebble.h>

// Draws an animated stick figure doing `exercise` (index into GTG_EXERCISES) inside `box`.
// `elapsed_ms` drives the animation; the figure loops through the movement.
void figure_draw(GContext *ctx, GRect box, int exercise, uint32_t elapsed_ms);
