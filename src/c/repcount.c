#include "repcount.h"
#include <string.h>

// Candidates: x, y, z and x + y - z (sit-ups move along a diagonal). Tuned on João's recorded
// sets of 2026-11-30 (push-ups, squats, sit-ups at 15, 8 and 3 reps): 7 of 9 exact, off by 2 on
// 15 push-ups and by 1 on 8 sit-ups.

#define HZ 25
#define HP_HALF 37        // high-pass: subtract a centered 3 s moving average
#define SMOOTH 6          // trailing moving average, 0.24 s
#define MIN_GAP 15        // samples between reps, 0.6 s
#define LAG_MIN 20        // 0.8 s
#define LAG_MAX 125       // 5 s
#define AMP_WIN 10

static float s_work[RC_MAX_SAMPLES];

static float prv_abs(float v) {
  return v < 0 ? -v : v;
}

static float prv_sqrt(float v) {
  if (v <= 0) {
    return 0;
  }
  float r = v > 1 ? v / 2 : 1;
  for (int i = 0; i < 20; i++) {
    r = 0.5f * (r + v / r);
  }
  return r;
}

static int32_t prv_cand(const int16_t *s, int k) {
  switch (k) {
    case 0: return s[0];
    case 1: return s[1];
    case 2: return s[2];
    default: return (int32_t)s[0] + s[1] - s[2];
  }
}

void repcount_init(RepCounter *rc) {
  memset(rc, 0, sizeof(*rc));
}

void repcount_add(RepCounter *rc, int16_t x, int16_t y, int16_t z, uint32_t t_ms) {
  if (rc->n < RC_MAX_SAMPLES) {
    rc->buf[rc->n][0] = x;
    rc->buf[rc->n][1] = y;
    rc->buf[rc->n][2] = z;
  }
  int16_t s[3] = {x, y, z};
  bool first = rc->n == 0;
  if (first) {
    rc->first_ms = t_ms;
  }
  rc->n = rc->n < RC_MAX_SAMPLES ? rc->n + 1 : rc->n;

  for (int k = 0; k < RC_CANDS; k++) {
    float v = (float)prv_cand(s, k);
    if (first) {
      rc->base[k] = v;
    }
    float hp = v - rc->base[k];
    rc->base[k] += (v - rc->base[k]) / 50.0f;
    rc->smooth[k] += (hp - rc->smooth[k]) * 0.3f;
    rc->dev[k] += (prv_abs(rc->smooth[k]) - rc->dev[k]) * 0.03f;
    if (rc->n < HZ) {
      continue;
    }
    float th = rc->dev[k] * 0.6f;
    if (rc->smooth[k] > th && rc->state[k] != 1) {
      if (rc->state[k] == -1 && t_ms - rc->last_peak_ms[k] >= MIN_GAP * 40) {
        rc->live[k]++;
        rc->last_peak_ms[k] = t_ms;
        rc->last_any_peak_ms = t_ms;
      }
      rc->state[k] = 1;
    } else if (rc->smooth[k] < -th && rc->state[k] != -1) {
      rc->state[k] = -1;
    }
  }
}

int repcount_live(const RepCounter *rc) {
  int best = 0;
  float dev = -1;
  for (int k = 0; k < RC_CANDS; k++) {
    if (rc->dev[k] > dev) {
      dev = rc->dev[k];
      best = rc->live[k];
    }
  }
  return best;
}

uint32_t repcount_idle_ms(const RepCounter *rc, uint32_t now_ms) {
  uint32_t from = rc->last_any_peak_ms ? rc->last_any_peak_ms : rc->first_ms;
  return now_ms > from ? now_ms - from : 0;
}

// Fills s_work with the high-passed, smoothed candidate k.
static void prv_signal(const RepCounter *rc, int k) {
  int n = rc->n;
  int32_t sum = 0;
  int a = 0, b = 0;  // window [a, b)
  for (int i = 0; i < n; i++) {
    int lo = i - HP_HALF < 0 ? 0 : i - HP_HALF;
    int hi = i + HP_HALF + 1 > n ? n : i + HP_HALF + 1;
    while (b < hi) {
      sum += prv_cand(rc->buf[b++], k);
    }
    while (a < lo) {
      sum -= prv_cand(rc->buf[a++], k);
    }
    s_work[i] = (float)prv_cand(rc->buf[i], k) - (float)sum / (b - a);
  }
  float ring[SMOOTH];
  float rsum = 0;
  for (int i = 0; i < n; i++) {
    float v = s_work[i];
    if (i >= SMOOTH) {
      rsum -= ring[i % SMOOTH];
    }
    ring[i % SMOOTH] = v;
    rsum += v;
    s_work[i] = rsum / (i + 1 < SMOOTH ? i + 1 : SMOOTH);
  }
}

static float prv_periodicity(int n) {
  float mean = 0;
  for (int i = 0; i < n; i++) {
    mean += s_work[i];
  }
  mean /= n;
  float r0 = 0;
  for (int i = 0; i < n; i += 2) {
    float d = s_work[i] - mean;
    r0 += d * d;
  }
  r0 /= (n + 1) / 2;
  if (r0 <= 0) {
    return 0;
  }
  float best = 0;
  int max_lag = LAG_MAX < n / 2 ? LAG_MAX : n / 2;
  for (int lag = LAG_MIN; lag < max_lag; lag += 2) {
    float r = 0;
    int cnt = 0;
    for (int i = 0; i + lag < n; i += 2) {
      r += (s_work[i] - mean) * (s_work[i + lag] - mean);
      cnt++;
    }
    r = r / cnt / r0;
    if (r > best) {
      best = r;
    }
  }
  return best;
}

static int prv_peaks(int n, uint16_t *out) {
  float mean = 0, var = 0;
  for (int i = 0; i < n; i++) {
    mean += s_work[i];
  }
  mean /= n;
  for (int i = 0; i < n; i++) {
    float d = s_work[i] - mean;
    var += d * d;
  }
  float sd = prv_sqrt(var / n);
  float hi = mean + 0.5f * sd, lo = mean - 0.5f * sd;
  int state = 0, count = 0;
  for (int i = 0; i < n; i++) {
    float x = s_work[i];
    if (x > hi && state != 1) {
      if (state == -1 && (count == 0 || i - out[count - 1] >= MIN_GAP) && count < RC_MAX_PEAKS) {
        out[count++] = (uint16_t)i;
      }
      state = 1;
    } else if (x < lo && state != -1) {
      state = -1;
    }
  }
  return count;
}

static float prv_amp(int n, int p) {
  int a = p - AMP_WIN < 0 ? 0 : p - AMP_WIN;
  int b = p + AMP_WIN > n ? n : p + AMP_WIN;
  float m = s_work[a];
  for (int i = a; i < b; i++) {
    if (s_work[i] > m) {
      m = s_work[i];
    }
  }
  return m;
}

RepResult repcount_result(const RepCounter *rc) {
  RepResult r = {0, 100, 0};
  int n = rc->n;
  if (n < 2 * HZ) {
    r.reps = repcount_live(rc);
    return r;
  }

  int best_k = 0;
  float best_p = -1;
  for (int k = 0; k < RC_CANDS; k++) {
    prv_signal(rc, k);
    float p = prv_periodicity(n);
    if (p > best_p) {
      best_p = p;
      best_k = k;
    }
  }
  prv_signal(rc, best_k);

  static uint16_t pk[RC_MAX_PEAKS];
  static float amp[RC_MAX_PEAKS];
  static float sorted[RC_MAX_PEAKS];
  int count = prv_peaks(n, pk);
  int lo = 0, hi = count;
  if (count >= 3) {
    for (int i = 0; i < count; i++) {
      amp[i] = prv_amp(n, pk[i]);
      sorted[i] = amp[i];
    }
    for (int i = 1; i < count; i++) {
      float v = sorted[i];
      int j = i - 1;
      while (j >= 0 && sorted[j] > v) {
        sorted[j + 1] = sorted[j];
        j--;
      }
      sorted[j + 1] = v;
    }
    float med = sorted[count / 2];
    for (int pass = 0; pass < 2; pass++) {
      if (hi - lo > 2 && amp[lo] < 0.5f * med) {
        lo++;
      }
      if (hi - lo > 2 && amp[hi - 1] < 0.5f * med) {
        hi--;
      }
    }
  }
  // Then drop edge peaks whose gap to the next one is far off the median gap: getting into
  // position before the first rep, getting up after the last one.
  if (hi - lo >= 4) {
    static uint16_t gaps[RC_MAX_PEAKS];
    int m = hi - lo - 1;
    for (int i = 0; i < m; i++) {
      gaps[i] = pk[lo + i + 1] - pk[lo + i];
    }
    for (int i = 1; i < m; i++) {
      uint16_t v = gaps[i];
      int j = i - 1;
      while (j >= 0 && gaps[j] > v) {
        gaps[j + 1] = gaps[j];
        j--;
      }
      gaps[j + 1] = v;
    }
    float med_gap = gaps[m / 2];

    // Weak peaks after a pause at the end (getting up) or before a pause at the start (getting
    // down): cut them as a block.
    float med_amp = 0;
    {
      static float a2[RC_MAX_PEAKS];
      int k = hi - lo;
      for (int i = 0; i < k; i++) {
        a2[i] = amp[lo + i];
      }
      for (int i = 1; i < k; i++) {
        float v = a2[i];
        int j = i - 1;
        while (j >= 0 && a2[j] > v) {
          a2[j + 1] = a2[j];
          j--;
        }
        a2[j + 1] = v;
      }
      med_amp = a2[k / 2];
    }
    for (int j = hi - 1; j >= lo + 3; j--) {
      if (pk[j] - pk[j - 1] > med_gap * 1.5f) {
        bool weak = true;
        for (int i = j; i < hi; i++) {
          weak = weak && amp[i] < med_amp * 0.6f;
        }
        if (weak) {
          hi = j;
        }
        break;
      }
    }
    for (int j = lo + 1; j <= hi - 3; j++) {
      if (pk[j] - pk[j - 1] > med_gap * 1.5f) {
        bool weak = true;
        for (int i = lo; i < j; i++) {
          weak = weak && amp[i] < med_amp * 0.6f;
        }
        if (weak) {
          lo = j;
        }
        break;
      }
    }
    for (int pass = 0; pass < 3 && hi - lo > 3; pass++) {
      float last = pk[hi - 1] - pk[hi - 2];
      if (last > med_gap * 1.6f || last < med_gap * 0.5f) {
        hi--;
      }
    }
    for (int pass = 0; pass < 2 && hi - lo > 3; pass++) {
      float first = pk[lo + 1] - pk[lo];
      if (first > med_gap * 1.6f || first < med_gap * 0.5f) {
        lo++;
      }
    }
  }
  r.reps = hi - lo;

  int intervals = r.reps - 1;
  if (intervals >= 1) {
    static uint16_t iv[RC_MAX_PEAKS];
    for (int i = 0; i < intervals; i++) {
      iv[i] = pk[lo + i + 1] - pk[lo + i];
    }
    static uint16_t ivs[RC_MAX_PEAKS];
    memcpy(ivs, iv, sizeof(uint16_t) * intervals);
    for (int i = 1; i < intervals; i++) {
      uint16_t v = ivs[i];
      int j = i - 1;
      while (j >= 0 && ivs[j] > v) {
        ivs[j + 1] = ivs[j];
        j--;
      }
      ivs[j + 1] = v;
    }
    r.median_interval_ms = ivs[intervals / 2] * 1000 / HZ;
    if (intervals >= 6) {
      int third = intervals / 3;
      int first = 0, last = 0;
      for (int i = 0; i < third; i++) {
        first += iv[i];
        last += iv[intervals - 1 - i];
      }
      r.slowdown_pct = first > 0 ? last * 100 / first : 100;
    }
  }
  return r;
}

// The live count is the number on screen when the set ends, and the target buzz comes from it.
// The batch pass may trim reps (getting up, reaching for the button) but never adds any, so
// the result never shows more than what the user saw (João, 2026-12-01: 12 on screen, 17 saved).
RepResult repcount_final(const RepCounter *rc) {
  RepResult r = repcount_result(rc);
  int live = repcount_live(rc);
  if (r.reps > live) {
    r.reps = live;
  }
  return r;
}
