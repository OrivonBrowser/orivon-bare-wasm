// tcgetattr on what is not a terminal: ENOTTY, as Linux.
// covers: b:63
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>
static void ask(const char *w, int fd) { struct termios t; struct winsize z; errno = 0; int r = tcgetattr(fd, &t); int e = errno; int a = isatty(fd); errno = 0; int q = ioctl(fd, TIOCGWINSZ, &z); printf("%s: tcgetattr %d %d isatty %d winsize %d\n", w, r, r ? e == ENOTTY : 0, a, q); }
int main(void) {
  int p[2]; pipe(p); ask("pipe read", p[0]); ask("pipe write", p[1]);
  int f = open("tt", O_RDWR | O_CREAT, 0600); ask("file", f); close(f); unlink("tt");
  f = open("/dev/null", O_RDWR); ask("null", f); close(f);
  { struct termios t; errno = 0; int r = tcgetattr(999, &t); printf("closed: %d %d\n", r, errno == EBADF); }
  /* isatty, which programs ask, still says no. */
  errno = 0; int a = isatty(p[0]); printf("isatty %d %d\n", a, errno == ENOTTY);
  return 0;
}
