// clock_nanosleep(2) on a clock Linux sleeps on no more than it sets it: ENOTSUP.
// covers: f:clock_nanosleep
#include <time.h>
#include "t.h"

int main(void) {
  static const int c[] = {CLOCK_MONOTONIC_RAW, CLOCK_MONOTONIC_COARSE, CLOCK_REALTIME_COARSE};
  for (int i = 0; i < 3; i++) { struct timespec q = {0, 1000}; SAY("%d: %s", i, en(clock_nanosleep(c[i], 0, &q, NULL))); }
  return 0;
}
