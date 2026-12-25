// signalfd() with Linux's numbers (linux_open.c says why each has a file).
#define _GNU_SOURCE
#include <signal.h>
#include <sys/signalfd.h>
#include "linux_numbers.h"

int __orivon_signalfd(int fd, const sigset_t *set, int flags) {
  int wire;
  return only(flags, L_CLOEXEC | L_NONBLOCK, &wire) ? -1 : signalfd(fd, set, wire);
}
