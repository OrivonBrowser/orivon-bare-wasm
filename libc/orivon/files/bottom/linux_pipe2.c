// pipe2() with Linux's numbers (linux_open.c says why each has a file).
#define _GNU_SOURCE
#include <unistd.h>
#include "linux_numbers.h"

int __orivon_pipe2(int ends[2], int flags) {
  int wire;
  // O_DIRECT is refused: a pipe here keeps no packets, and Linux before it had them answers EINVAL.
  return only(flags, L_CLOEXEC | L_NONBLOCK, &wire) ? -1 : pipe2(ends, wire);
}
