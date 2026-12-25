// close_range and closefrom: the host closes the whole range at once.
#define _GNU_SOURCE
#include <unistd.h>
#include "syscall.h"

int close_range(unsigned first, unsigned last, int flags) {
  return syscall(SYS_close_range, first, last, flags);
}

void closefrom(int first) {
  __syscall(SYS_close_range, first < 0 ? 0 : first, ~0U, 0);
}
