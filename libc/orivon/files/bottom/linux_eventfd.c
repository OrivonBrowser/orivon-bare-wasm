// eventfd() with Linux's numbers (linux_open.c says why each has a file).
#define _GNU_SOURCE
#include <sys/eventfd.h>
#include "linux_numbers.h"

int __orivon_eventfd(unsigned count, int flags) {
  int wire;
  if (only(flags & ~EFD_SEMAPHORE, L_CLOEXEC | L_NONBLOCK, &wire)) return -1;
  return eventfd(count, wire | (flags & EFD_SEMAPHORE));
}
