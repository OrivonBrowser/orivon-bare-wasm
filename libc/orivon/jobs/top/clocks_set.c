// Reading the kernel's clock adjustment works; changing it needs a right, which the host answers.
#define _GNU_SOURCE
#include <errno.h>
#include <sys/time.h>
#include <sys/timex.h>
#include <time.h>
#include "syscall.h"

int clock_adjtime(clockid_t clock, struct timex *t) {
  return syscall(SYS_clock_adjtime, clock, t);
}

int adjtimex(struct timex *t) {
  return syscall(SYS_adjtimex, t);
}

int adjtime(const struct timeval *delta, struct timeval *old) {
  if (delta) {
    errno = EPERM;
    return -1;
  }
  if (old) *old = (struct timeval){0};
  return 0;
}

int settimeofday(const struct timeval *time_of_day, const struct timezone *zone) {
  return syscall(SYS_settimeofday, time_of_day, zone);
}

int stime(const time_t *seconds) {
  struct timeval time_of_day = { .tv_sec = *seconds };
  return settimeofday(&time_of_day, 0);
}
