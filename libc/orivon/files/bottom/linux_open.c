// What a program's own calls reach: each takes Linux's numbers and hands the plain symbol the wire ones. One call to a file:
// an object taken from the archive brings all it names, and <aio.h> or <spawn.h> change how other calls behave.
#define _GNU_SOURCE
#include <stdarg.h>
#include <sys/types.h>
#include <unistd.h>
#include "linux_numbers.h"

int __orivon_open(const char *path, int flags, ...) {
  mode_t mode = 0;
  if (flags & (L_CREAT | L_TMPFILE)) {
    va_list list;
    va_start(list, flags);
    mode = va_arg(list, mode_t);
    va_end(list);
  }
  return open(path, wire_flags(flags), mode);
}

int __orivon_openat(int folder, const char *path, int flags, ...) {
  mode_t mode = 0;
  if (flags & (L_CREAT | L_TMPFILE)) {
    va_list list;
    va_start(list, flags);
    mode = va_arg(list, mode_t);
    va_end(list);
  }
  return openat(folder, path, wire_flags(flags), mode);
}
