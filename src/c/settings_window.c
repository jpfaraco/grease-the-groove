#include "windows.h"
#include "gtg_shared.h"

typedef enum {
  ROW_NUDGES,
  ROW_EXERCISE,
  ROW_START,
  ROW_END,
  ROW_SIT,
  ROW_MAX,
  ROW_GAP,
  ROW_TRY,
#ifdef GTG_DEV
  ROW_CALIB,
#endif
  ROW_COUNT,
} SettingsRow;

static Window *s_window;
static MenuLayer *s_menu;

static uint16_t prv_rows(MenuLayer *menu, uint16_t section, void *context) {
  return ROW_COUNT;
}

static void prv_draw_row(GContext *ctx, const Layer *cell, MenuIndex *index, void *context) {
  static char value[32];
  const char *title = "";
  switch (index->row) {
    case ROW_NUDGES:
      title = "Nudges";
      snprintf(value, sizeof(value), "%s", gtg_read(GTG_KEY_PAUSED, 0) ? "Paused" : "On");
      break;
    case ROW_EXERCISE: {
      title = "Exercises";
      int32_t mask = gtg_enabled();
      int len = 0;
      value[0] = '\0';
      for (int i = 0; i < GTG_EXERCISE_COUNT && len < (int)sizeof(value) - 1; i++) {
        if (mask & (1 << i)) {
          len += snprintf(value + len, sizeof(value) - len, "%s%s", len ? ", " : "", GTG_EXERCISES[i]);
        }
      }
      break;
    }
    case ROW_START:
      title = "Start";
      snprintf(value, sizeof(value), "%d:00", (int)gtg_setting(GTG_KEY_START_HOUR));
      break;
    case ROW_END:
      title = "End";
      snprintf(value, sizeof(value), "%d:00", (int)gtg_setting(GTG_KEY_END_HOUR));
      break;
    case ROW_SIT:
      title = "Nudge after still for";
      snprintf(value, sizeof(value), "%d min", (int)gtg_setting(GTG_KEY_SIT_MINUTES));
      break;
    case ROW_MAX:
      title = "Max nudges a day";
      snprintf(value, sizeof(value), "%d", (int)gtg_setting(GTG_KEY_MAX_PER_DAY));
      break;
    case ROW_GAP:
      title = "Min time between nudges";
      snprintf(value, sizeof(value), "%d min", (int)gtg_setting(GTG_KEY_GAP_MINUTES));
      break;
#ifdef GTG_DEV
    case ROW_CALIB:
      title = "Sensor test";
      snprintf(value, sizeof(value), "Record a set (dev)");
      break;
#endif
    case ROW_TRY:
      title = "Do a set now";
      if (gtg_reps(gtg_next_exercise())) {
        snprintf(value, sizeof(value), "%d %s", (int)gtg_reps(gtg_next_exercise()), gtg_exercise_name());
      } else {
        snprintf(value, sizeof(value), "%s test set", gtg_exercise_name());
      }
      break;
  }
  menu_cell_basic_draw(ctx, cell, title, value, NULL);
}

static void prv_select(MenuLayer *menu, MenuIndex *index, void *context) {
  switch (index->row) {
    case ROW_NUDGES:
      persist_write_int(GTG_KEY_PAUSED, gtg_read(GTG_KEY_PAUSED, 0) ? 0 : 1);
      break;
    case ROW_EXERCISE:
      exercise_window_push();
      break;
    case ROW_START:
      picker_window_push("Start", GTG_KEY_START_HOUR, 5, 12, 1, PICKER_HOUR);
      break;
    case ROW_END:
      picker_window_push("End", GTG_KEY_END_HOUR, 13, 23, 1, PICKER_HOUR);
      break;
    case ROW_SIT:
      picker_window_push("Still for", GTG_KEY_SIT_MINUTES, 15, 120, 5, PICKER_MINUTES);
      break;
    case ROW_MAX:
      picker_window_push("Max a day", GTG_KEY_MAX_PER_DAY, 1, 12, 1, PICKER_PLAIN);
      break;
    case ROW_GAP:
      picker_window_push("Min gap", GTG_KEY_GAP_MINUTES, 30, 180, 15, PICKER_MINUTES);
      break;
#ifdef GTG_DEV
    case ROW_CALIB:
      calib_window_push();
      break;
#endif
    case ROW_TRY:
      prompt_window_push();
      break;
  }
  menu_layer_reload_data(menu);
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
  layer_add_child(root, menu_layer_get_layer(s_menu));
}

static void prv_appear(Window *window) {
  menu_layer_reload_data(s_menu);
}

static void prv_unload(Window *window) {
  menu_layer_destroy(s_menu);
  window_destroy(s_window);
  s_window = NULL;
}

void settings_window_refresh(void) {
  if (s_window) {
    menu_layer_reload_data(s_menu);
  }
}

void settings_window_push(void) {
  s_window = window_create();
  window_set_background_color(s_window, GColorBlack);
  window_set_window_handlers(s_window, (WindowHandlers){
      .load = prv_load,
      .appear = prv_appear,
      .unload = prv_unload,
  });
  window_stack_push(s_window, true);
}
