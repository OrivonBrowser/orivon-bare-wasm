// inotify_init1() with Linux's numbers (linux_open.c says why each has a file).
#define _GNU_SOURCE
#include <sys/inotify.h>
#include "linux_numbers.h"

int __orivon_inotify_init1(int flags) {
  int wire;
  return only(flags, L_CLOEXEC | L_NONBLOCK, &wire) ? -1 : inotify_init1(wire);
}
