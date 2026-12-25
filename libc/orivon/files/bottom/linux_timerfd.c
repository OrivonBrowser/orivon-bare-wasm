// timerfd_create() with Linux's numbers (linux_open.c says why each has a file).
#define _GNU_SOURCE
#include <sys/timerfd.h>
#include "linux_numbers.h"

int __orivon_timerfd_create(int clock, int flags) {
  int wire;
  return only(flags, L_CLOEXEC | L_NONBLOCK, &wire) ? -1 : timerfd_create(clock, wire);
}
