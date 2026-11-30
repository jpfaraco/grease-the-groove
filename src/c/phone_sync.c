#include "windows.h"
#include "gtg_shared.h"

// Settings sync with the Clay page in the Pebble phone app.
// Phone -> watch: the page's values when João saves. Watch -> phone: current values when the
// phone JS starts (it sends Request), so the page shows what is on the watch.

static int32_t prv_int(const Tuple *t) {
  if (t->type == TUPLE_CSTRING) {
    return atoi(t->value->cstring);
  }
  switch (t->length) {
    case 1: return t->type == TUPLE_INT ? t->value->int8 : t->value->uint8;
    case 2: return t->type == TUPLE_INT ? t->value->int16 : t->value->uint16;
    default: return t->value->int32;
  }
}

static int32_t prv_clamp(int32_t v, int32_t lo, int32_t hi) {
  return v < lo ? lo : (v > hi ? hi : v);
}

static void prv_send_settings(void) {
  DictionaryIterator *out;
  if (app_message_outbox_begin(&out) != APP_MSG_OK) {
    return;
  }
  dict_write_int32(out, MESSAGE_KEY_NudgesOn, gtg_read(GTG_KEY_PAUSED, 0) ? 0 : 1);
  int32_t mask = gtg_enabled();
  for (int i = 0; i < GTG_EXERCISE_COUNT; i++) {
    dict_write_int32(out, MESSAGE_KEY_Exercises + i, (mask >> i) & 1);
  }
  dict_write_int32(out, MESSAGE_KEY_StartHour, gtg_setting(GTG_KEY_START_HOUR));
  dict_write_int32(out, MESSAGE_KEY_EndHour, gtg_setting(GTG_KEY_END_HOUR));
  dict_write_int32(out, MESSAGE_KEY_SitMinutes, gtg_setting(GTG_KEY_SIT_MINUTES));
  dict_write_int32(out, MESSAGE_KEY_MaxPerDay, gtg_setting(GTG_KEY_MAX_PER_DAY));
  dict_write_int32(out, MESSAGE_KEY_GapMinutes, gtg_setting(GTG_KEY_GAP_MINUTES));
  app_message_outbox_send();
}

static void prv_store(DictionaryIterator *iter, uint32_t message_key, uint32_t persist_key,
                      int32_t lo, int32_t hi) {
  Tuple *t = dict_find(iter, message_key);
  if (t) {
    persist_write_int(persist_key, prv_clamp(prv_int(t), lo, hi));
  }
}

static void prv_inbox(DictionaryIterator *iter, void *context) {
  if (dict_find(iter, MESSAGE_KEY_Request)) {
    prv_send_settings();
    return;
  }
  Tuple *on = dict_find(iter, MESSAGE_KEY_NudgesOn);
  if (on) {
    persist_write_int(GTG_KEY_PAUSED, prv_int(on) ? 0 : 1);
  }
  int32_t mask = 0;
  bool any = false;
  for (int i = 0; i < GTG_EXERCISE_COUNT; i++) {
    Tuple *t = dict_find(iter, MESSAGE_KEY_Exercises + i);
    if (t) {
      any = true;
      mask |= prv_int(t) ? (1 << i) : 0;
    }
  }
  if (any && mask) {
    persist_write_int(GTG_KEY_ENABLED, mask);
  }
  prv_store(iter, MESSAGE_KEY_StartHour, GTG_KEY_START_HOUR, 5, 12);
  prv_store(iter, MESSAGE_KEY_EndHour, GTG_KEY_END_HOUR, 13, 23);
  prv_store(iter, MESSAGE_KEY_SitMinutes, GTG_KEY_SIT_MINUTES, 15, 120);
  prv_store(iter, MESSAGE_KEY_MaxPerDay, GTG_KEY_MAX_PER_DAY, 1, 12);
  prv_store(iter, MESSAGE_KEY_GapMinutes, GTG_KEY_GAP_MINUTES, 30, 180);
  home_window_refresh();
  settings_window_refresh();
  vibes_short_pulse();
}

void phone_sync_init(void) {
  app_message_register_inbox_received(prv_inbox);
  app_message_open(256, 256);
}
