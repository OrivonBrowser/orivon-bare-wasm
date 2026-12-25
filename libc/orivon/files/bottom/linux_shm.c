// shm_open() with Linux's numbers (linux_open.c says why each has a file).
#define _GNU_SOURCE
#include <sys/mman.h>
#include "linux_numbers.h"

// Through a pointer: in a program that loads libraries the host reads the code for a direct call of what shares, and
// the whole library is in it.
static int (*const volatile plain)(const char *, int, mode_t) = shm_open;

int __orivon_shm_open(const char *name, int flags, mode_t mode) { return plain(name, wire_flags(flags), mode); }
