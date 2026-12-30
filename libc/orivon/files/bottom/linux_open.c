// What a program's own calls reach: each takes Linux's numbers and hands the plain symbol the wire ones. One call to a file:
// an object taken from the archive brings all it names, and <aio.h> or <spawn.h> change how other calls behave.
#define _GNU_SOURCE
#include <errno.h>
#include <stdarg.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <unistd.h>
#include "linux_numbers.h"

// As on Linux, a session leader with no terminal takes the pseudo terminal it opens, unless it says O_NOCTTY. The
// request is refused to everybody else, so it is made without asking who the caller is.
static int take_terminal(int fd, const char *path, int flags) {
  if (fd >= 0 && !(flags & 0400 /* O_NOCTTY */) && !strncmp(path, "/dev/pts/", 9)) {
    int error = errno;
    ioctl(fd, TIOCSCTTY, 0);
    errno = error;
  }
  return fd;
}

int __orivon_open(const char *path, int flags, ...) {
  mode_t mode = 0;
  if (flags & (L_CREAT | L_TMPFILE)) {
    va_list list;
    va_start(list, flags);
    mode = va_arg(list, mode_t);
    va_end(list);
  }
  return take_terminal(open(path, wire_flags(flags), mode), path, flags);
}

int __orivon_openat(int folder, const char *path, int flags, ...) {
  mode_t mode = 0;
  if (flags & (L_CREAT | L_TMPFILE)) {
    va_list list;
    va_start(list, flags);
    mode = va_arg(list, mode_t);
    va_end(list);
  }
  return take_terminal(openat(folder, path, wire_flags(flags), mode), path, flags);
}
