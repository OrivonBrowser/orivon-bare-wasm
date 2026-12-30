// clock_settime(2) by an ordinary user, and what it refuses whoever asks.
// covers: f:clock_settime
#include <time.h>
#include "t.h"

int main(void) {
  struct timespec now; clock_gettime(CLOCK_REALTIME, &now);
  R("set the calendar clock", clock_settime(CLOCK_REALTIME, &now));
  R("set the steady clock", clock_settime(CLOCK_MONOTONIC, &now));
  R("bad clock", clock_settime(1000, &now));
  now = (struct timespec){0, 2000000000}; R("bad nsec", clock_settime(CLOCK_REALTIME, &now));
  return 0;
}
