// sem_open() with Linux's numbers (linux_open.c says why each has a file).
#define _GNU_SOURCE
#include <semaphore.h>
#include <stdarg.h>
#include "linux_numbers.h"

// Through a pointer: in a program that loads libraries the host reads the code for a direct call of what shares, and
// the whole library is in it.
static sem_t *(*const volatile plain)(const char *, int, ...) = sem_open;

sem_t *__orivon_sem_open(const char *name, int flags, ...) {
  mode_t mode = 0;
  unsigned value = 0;
  if (flags & L_CREAT) {
    va_list list;
    va_start(list, flags);
    mode = va_arg(list, mode_t);
    value = va_arg(list, unsigned);
    va_end(list);
  }
  return plain(name, wire_flags(flags), mode, value);
}
