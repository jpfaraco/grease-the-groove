#include "windows.h"
#include "gtg_shared.h"

// Settings come only from the Clay page in the Pebble phone app. The phone is the source of
// truth: when João saves, the values arrive here and are stored on the watch.
//
// Backup: uninstalling the app wipes its storage on the watch (João lost his history on
// 2026-12-01 reinstalling to update). After every set the watch sends its history, reps and
// settings to the phone as one blob. The phone sends it back each time the app opens, and
// the watch applies it only while its storage is fresh (no set recorded yet).

// Integer keys, then data keys, in the backup blob. Each record: key, length, bytes.
static const uint8_t INT_KEYS[] = {
  GTG_KEY_REPS, GTG_KEY_DONE_TODAY, GTG_KEY_PROMPTS_TODAY, GTG_KEY_LAST_PROMPT, GTG_KEY_WEEK,
  GTG_KEY_WEEK_DONE, GTG_KEY_WEEK_PROMPTS, GTG_KEY_DAY, GTG_KEY_REPS_TODAY, GTG_KEY_PAUSED,
  GTG_KEY_EXERCISE, GTG_KEY_START_HOUR, GTG_KEY_END_HOUR, GTG_KEY_SIT_MINUTES,
  GTG_KEY_MAX_PER_DAY, GTG_KEY_GAP_MINUTES, GTG_KEY_ENABLED, GTG_KEY_NEXT_EXERCISE,
  GTG_KEY_REPS_BASE + 0, GTG_KEY_REPS_BASE + 1, GTG_KEY_REPS_BASE + 2, GTG_KEY_REPS_BASE + 3,
  GTG_KEY_REPS_BASE + 4, GTG_KEY_EASY_BASE + 0, GTG_KEY_EASY_BASE + 1, GTG_KEY_EASY_BASE + 2,
  GTG_KEY_EASY_BASE + 3, GTG_KEY_EASY_BASE + 4,
};
static const uint8_t DATA_KEYS[] = {
  GTG_KEY_HISTORY, GTG_KEY_TODAY_EX, GTG_KEY_WEEK_EX, GTG_KEY_MONTH_TOTAL,
};
#define BACKUP_MAX 420
#define DATA_MAX 128

void phone_sync_backup(void) {
  static uint8_t buf[BACKUP_MAX];
  size_t n = 0;
  for (size_t i = 0; i < sizeof(INT_KEYS); i++) {
    uint8_t k = INT_KEYS[i];
    if (!persist_exists(k)) {
      continue;
    }
    int32_t v = persist_read_int(k);
    buf[n++] = k;
    buf[n++] = 4;
    memcpy(&buf[n], &v, 4);
    n += 4;
  }
  for (size_t i = 0; i < sizeof(DATA_KEYS); i++) {
    uint8_t k = DATA_KEYS[i];
    int size = persist_exists(k) ? persist_get_size(k) : 0;
    if (size <= 0 || size > DATA_MAX || n + 2 + size > BACKUP_MAX) {
      continue;
    }
    buf[n++] = k;
    buf[n++] = (uint8_t)size;
    persist_read_data(k, &buf[n], size);
    n += size;
  }
  DictionaryIterator *it;
  if (n == 0 || app_message_outbox_begin(&it) != APP_MSG_OK) {
    return;
  }
  dict_write_data(it, MESSAGE_KEY_Backup, buf, n);
  app_message_outbox_send();
}

static bool prv_is_int_key(uint8_t k) {
  for (size_t i = 0; i < sizeof(INT_KEYS); i++) {
    if (INT_KEYS[i] == k) {
      return true;
    }
  }
  return false;
}

static bool prv_is_data_key(uint8_t k) {
  for (size_t i = 0; i < sizeof(DATA_KEYS); i++) {
    if (DATA_KEYS[i] == k) {
      return true;
    }
  }
  return false;
}

// Returns true when the backup was applied.
static bool prv_restore(const Tuple *t) {
  if (persist_exists(GTG_KEY_HAS_DATA)) {
    // This watch already has its own sets: keep them and refresh the phone's copy instead.
    phone_sync_backup();
    return false;
  }
  const uint8_t *b = t->value->data;
  size_t len = t->length, i = 0;
  while (i + 2 <= len) {
    uint8_t k = b[i], size = b[i + 1];
    if (i + 2 + size > len) {
      break;
    }
    if (size == 4 && prv_is_int_key(k)) {
      int32_t v;
      memcpy(&v, &b[i + 2], 4);
      persist_write_int(k, v);
    } else if (size <= DATA_MAX && prv_is_data_key(k)) {
      persist_write_data(k, &b[i + 2], size);
    }
    i += 2 + size;
  }
  persist_write_int(GTG_KEY_HAS_DATA, 1);
  time_t now = time(NULL);
  gtg_roll_day(now);
  gtg_roll_week(now);
  return true;
}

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

static void prv_store(DictionaryIterator *iter, uint32_t message_key, uint32_t persist_key,
                      int32_t lo, int32_t hi) {
  Tuple *t = dict_find(iter, message_key);
  if (t) {
    persist_write_int(persist_key, prv_clamp(prv_int(t), lo, hi));
  }
}

static void prv_inbox(DictionaryIterator *iter, void *context) {
  Tuple *restore = dict_find(iter, MESSAGE_KEY_Restore);
  if (restore) {
    if (prv_restore(restore)) {
      home_window_refresh();
      vibes_short_pulse();
    }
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
  vibes_short_pulse();
}

void phone_sync_init(void) {
  app_message_register_inbox_received(prv_inbox);
  app_message_open(512, 512);
}
