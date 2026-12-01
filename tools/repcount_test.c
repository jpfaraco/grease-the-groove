// Runs the rep counter over recorded sets.
// Input on stdin: per set a header "SET <exercise> <reported_reps> <n_samples>" followed by
// n_samples lines "t_ms x y z". Build: gcc -O2 -I src/c tools/repcount_test.c src/c/repcount.c -o rctest
// Run: cat tools/fixtures/*.txt | ./rctest   (recorded sets, João's wrist, 2026-11-30)
#include <stdio.h>
#include "repcount.h"

int main(void) {
  char ex[32];
  int reported, n, total_err = 0, sets = 0;
  static RepCounter rc;
  int live_err = 0;
  while (scanf(" SET %31s %d %d", ex, &reported, &n) == 3) {
    repcount_init(&rc);
    for (int i = 0; i < n; i++) {
      unsigned t;
      int x, y, z;
      if (scanf("%u %d %d %d", &t, &x, &y, &z) != 4) return 1;
      repcount_add(&rc, x, y, z, t);
    }
    RepResult r = repcount_result(&rc);
    int le = repcount_live(&rc) - reported; live_err += le < 0 ? -le : le;
    int err = r.reps - reported;
    total_err += err < 0 ? -err : err;
    sets++;
    printf("%-9s reported %2d live %2d counted %2d slowdown %3d%% median %4d ms\n", ex, reported, repcount_live(&rc), r.reps,
           r.slowdown_pct, r.median_interval_ms);
  }
  printf("sets %d, total abs error %d (live counter %d)\n", sets, total_err, live_err);
  return 0;
}
