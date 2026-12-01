#include "windows.h"
#include "gtg_shared.h"

// "Do a set now": pick any exercise and go straight to its nudge screen.

static Window *s_window;
static MenuLayer *s_menu;

#ifdef GTG_DEV
#define EXTRA_ROWS 1
#else
#define EXTRA_ROWS 0
#endif

static uint16_t prv_rows(MenuLayer *menu, uint16_t section, void *context) {
  return GTG_EXERCISE_COUNT + EXTRA_ROWS;
}

static void prv_draw_row(GContext *ctx, const Layer *cell, MenuIndex *index, void *context) {
  static char sub[32];
  int e = index->row;
  if (e >= GTG_EXERCISE_COUNT) {
    menu_cell_basic_draw(ctx, cell, "Sensor test", "record a set (dev)", NULL);
    return;
  }
  int32_t reps = gtg_reps(e);
  bool on = gtg_enabled() & (1 << e);
  if (reps) {
    snprintf(sub, sizeof(sub), "%d reps%s", (int)reps, on ? "" : " · not in rotation");
  } else {
    snprintf(sub, sizeof(sub), "test set%s", on ? "" : " · not in rotation");
  }
  menu_cell_basic_draw(ctx, cell, GTG_EXERCISES[e], sub, NULL);
}

static void prv_select(MenuLayer *menu, MenuIndex *index, void *context) {
  if (index->row >= GTG_EXERCISE_COUNT) {
    calib_window_push();
    return;
  }
  prompt_window_push_exercise(index->row);
}

static void prv_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  s_menu = menu_layer_create(layer_get_bounds(root));
  menu_layer_set_callbacks(s_menu, NULL, (MenuLayerCallbacks){
      .get_num_rows = prv_rows,
      .draw_row = prv_draw_row,
      .select_click = prv_select,
  });
  menu_layer_set_normal_colors(s_menu, GColorBlack, GColorWhite);
  menu_layer_set_highlight_colors(s_menu, PBL_IF_COLOR_ELSE(GColorChromeYellow, GColorWhite),
                                  GColorBlack);
  menu_layer_set_click_config_onto_window(s_menu, window);
  menu_layer_set_selected_index(s_menu, MenuIndex(0, gtg_next_exercise()), MenuRowAlignCenter,
                                false);
  layer_add_child(root, menu_layer_get_layer(s_menu));
}

static void prv_unload(Window *window) {
  menu_layer_destroy(s_menu);
  window_destroy(s_window);
  s_window = NULL;
}

void choose_window_push(void) {
  s_window = window_create();
  window_set_background_color(s_window, GColorBlack);
  window_set_window_handlers(s_window, (WindowHandlers){
      .load = prv_load,
      .unload = prv_unload,
  });
  window_stack_push(s_window, true);
}
