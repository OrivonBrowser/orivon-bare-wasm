// fcntl() with Linux's numbers (linux_open.c says why each has a file).
#define _GNU_SOURCE
#include <stdarg.h>
#include "linux_numbers.h"

// Linux's commands: F_DUPFD 0, F_GETLK 5 to F_SETLKW 7 (12 to 14 are the same with 64-bit offsets), F_DUPFD_CLOEXEC 1030.
int __orivon_fcntl(int fd, int command, ...) {
  va_list list;
  va_start(list, command);
  int argument = va_arg(list, int);
  va_end(list);
  switch (command) {
    case 0: return fcntl(fd, F_DUPFD, argument);
    case 1030: return fcntl(fd, F_DUPFD_CLOEXEC, argument);
    case 5: case 12: return fcntl(fd, F_GETLK, argument);
    case 6: case 13: return fcntl(fd, F_SETLK, argument);
    case 7: case 14: return fcntl(fd, F_SETLKW, argument);
    case 3: {
      int flags = fcntl(fd, F_GETFL);
      return flags < 0 ? flags : linux_flags(flags);
    }
    case 4: return fcntl(fd, F_SETFL, wire_bits(argument) & ~O_CLOEXEC);
    default: return fcntl(fd, command, argument);
  }
}
