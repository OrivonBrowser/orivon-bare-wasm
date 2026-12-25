// dup3() with Linux's numbers (linux_open.c says why each has a file).
#define _GNU_SOURCE
#include <unistd.h>
#include "linux_numbers.h"

int __orivon_dup3(int from, int to, int flags) {
  int wire;
  return only(flags, L_CLOEXEC, &wire) ? -1 : dup3(from, to, wire);
}
