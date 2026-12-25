// epoll_create1() with Linux's numbers (linux_open.c says why each has a file).
#define _GNU_SOURCE
#include <sys/epoll.h>
#include "linux_numbers.h"

int __orivon_epoll_create1(int flags) {
  int wire;
  return only(flags, L_CLOEXEC, &wire) ? -1 : epoll_create1(wire);
}
