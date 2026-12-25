// What glibc's headers turn calls into under _FORTIFY_SOURCE: the same call, with the room the destination has. Code built
// against them, and code that asks the compiler for the checks by name, ends here as with glibc when it would overrun.
#define _GNU_SOURCE
#include <limits.h>
#include <poll.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

_Noreturn void __chk_fail(void) {
  static const char line[] = "*** buffer overflow detected ***: terminated\n";
  write(2, line, sizeof line - 1);
  abort();
}

#define ROOM(wanted, room) do { if ((size_t)(wanted) > (size_t)(room)) __chk_fail(); } while (0)

void *__memcpy_chk(void *to, const void *from, size_t n, size_t room) { ROOM(n, room); return memcpy(to, from, n); }
void *__memmove_chk(void *to, const void *from, size_t n, size_t room) { ROOM(n, room); return memmove(to, from, n); }
void *__mempcpy_chk(void *to, const void *from, size_t n, size_t room) { ROOM(n, room); return mempcpy(to, from, n); }
void *__memset_chk(void *to, int byte, size_t n, size_t room) { ROOM(n, room); return memset(to, byte, n); }
char *__strcpy_chk(char *to, const char *from, size_t room) { ROOM(strlen(from) + 1, room); return strcpy(to, from); }
char *__stpcpy_chk(char *to, const char *from, size_t room) { ROOM(strlen(from) + 1, room); return stpcpy(to, from); }
char *__strncpy_chk(char *to, const char *from, size_t n, size_t room) { ROOM(n, room); return strncpy(to, from, n); }
char *__stpncpy_chk(char *to, const char *from, size_t n, size_t room) { ROOM(n, room); return stpncpy(to, from, n); }
char *__strcat_chk(char *to, const char *from, size_t room) { ROOM(strlen(to) + strlen(from) + 1, room); return strcat(to, from); }
char *__strncat_chk(char *to, const char *from, size_t n, size_t room) {
  ROOM(strlen(to) + strnlen(from, n) + 1, room);
  return strncat(to, from, n);
}

int __vsnprintf_chk(char *to, size_t n, int flag, size_t room, const char *format, va_list ap) {
  ROOM(n, room);
  return vsnprintf(to, n, format, ap);
}

int __vsprintf_chk(char *to, int flag, size_t room, const char *format, va_list ap) {
  if (!room) __chk_fail();
  va_list again;
  va_copy(again, ap);
  int wanted = vsnprintf(0, 0, format, again);
  va_end(again);
  if (wanted >= 0) ROOM(wanted + 1, room);
  return vsprintf(to, format, ap);
}

#define FORWARD(call) do { va_list ap; va_start(ap, format); int result = (call); va_end(ap); return result; } while (0)

int __snprintf_chk(char *to, size_t n, int flag, size_t room, const char *format, ...) { FORWARD(__vsnprintf_chk(to, n, flag, room, format, ap)); }
int __sprintf_chk(char *to, int flag, size_t room, const char *format, ...) { FORWARD(__vsprintf_chk(to, flag, room, format, ap)); }
int __vprintf_chk(int flag, const char *format, va_list ap) { return vprintf(format, ap); }
int __printf_chk(int flag, const char *format, ...) { FORWARD(vprintf(format, ap)); }
int __vfprintf_chk(FILE *stream, int flag, const char *format, va_list ap) { return vfprintf(stream, format, ap); }
int __fprintf_chk(FILE *stream, int flag, const char *format, ...) { FORWARD(vfprintf(stream, format, ap)); }
int __vdprintf_chk(int fd, int flag, const char *format, va_list ap) { return vdprintf(fd, format, ap); }
int __dprintf_chk(int fd, int flag, const char *format, ...) { FORWARD(vdprintf(fd, format, ap)); }
int __vasprintf_chk(char **to, int flag, const char *format, va_list ap) { return vasprintf(to, format, ap); }
int __asprintf_chk(char **to, int flag, const char *format, ...) { FORWARD(vasprintf(to, format, ap)); }

ssize_t __read_chk(int fd, void *to, size_t n, size_t room) { ROOM(n, room); return read(fd, to, n); }
ssize_t __pread_chk(int fd, void *to, size_t n, off_t at, size_t room) { ROOM(n, room); return pread(fd, to, n, at); }
ssize_t __recv_chk(int fd, void *to, size_t n, size_t room, int flags) { ROOM(n, room); return recv(fd, to, n, flags); }
ssize_t __readlink_chk(const char *path, char *to, size_t n, size_t room) { ROOM(n, room); return readlink(path, to, n); }
char *__getcwd_chk(char *to, size_t n, size_t room) { ROOM(n, room); return getcwd(to, n); }
char *__realpath_chk(const char *path, char *to, size_t room) { ROOM(PATH_MAX, room); return realpath(path, to); }
char *__fgets_chk(char *to, size_t room, int n, FILE *stream) { if (n > 0) ROOM(n, room); return fgets(to, n, stream); }
size_t __fread_chk(void *to, size_t room, size_t size, size_t count, FILE *stream) {
  if (size && count > room / size) __chk_fail();
  return fread(to, size, count, stream);
}
int __poll_chk(struct pollfd *fds, nfds_t count, int timeout, size_t room) {
  if (count > room / sizeof *fds) __chk_fail();
  return poll(fds, count, timeout);
}

int __register_atfork(void (*prepare)(void), void (*parent)(void), void (*child)(void), void *dso) {
  return pthread_atfork(prepare, parent, child);
}
