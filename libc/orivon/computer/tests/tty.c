// build: fork
// /dev/tty names the controlling terminal, whatever the standard streams are, and there is none without one.
// covers: p:/dev/tty
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

int main(void) {
  int m = posix_openpt(O_RDWR | O_NOCTTY); grantpt(m); unlockpt(m);
  int report[2]; pipe(report);
  struct winsize ws = {33, 111, 0, 0}; ioctl(m, TIOCSWINSZ, &ws);
  fflush(stdout);
  pid_t child = fork();
  if (!child) {
    FILE *o = fdopen(report[1], "w");
    setsid();
    int t = open("/dev/tty", O_RDWR);
    fprintf(o, "no terminal %d %d\n", t, t < 0 && errno == ENXIO);
    int s = open(ptsname(m), O_RDWR);
    t = open("/dev/tty", O_RDWR);
    fprintf(o, "with one %d isatty %d\n", t >= 0, isatty(t));
    struct stat st; fstat(t, &st); fprintf(o, "chr %d\n", S_ISCHR(st.st_mode) != 0);
    struct winsize w; ioctl(t, TIOCGWINSZ, &w); fprintf(o, "size %d %d\n", w.ws_row, w.ws_col);
    struct termios tio; int got = tcgetattr(t, &tio); fprintf(o, "attr %d echo %d\n", got, (tio.c_lflag & ECHO) != 0);
    fprintf(o, "foreground %d sid %d\n", tcgetpgrp(t) == getpgrp(), tcgetsid(t) == getpid());
    write(t, "to the terminal\n", 16);
    char b[64] = {0}; ssize_t n = read(t, b, sizeof b - 1); fprintf(o, "read %zd %s", n, b);
    FILE *f = fopen("/dev/tty", "w"); fputs("by stdio\n", f); fclose(f);
    close(s); close(t); fclose(o); _exit(0);
  }
  close(report[1]);
  char got[256] = {0}; int len = 0, sent = 0;
  while (len < 100) {
    struct pollfd p = {m, POLLIN, 0};
    if (poll(&p, 1, 3000) <= 0) break;
    ssize_t n = read(m, got + len, sizeof got - 1 - len); if (n <= 0) break; len += n;
    if (!sent && strstr(got, "terminal")) { write(m, "typed\n", 6); sent = 1; }
    if (strstr(got, "by stdio")) break;
  }
  int st; waitpid(child, &st, 0);
  FILE *r = fdopen(report[0], "r"); char line[128]; while (fgets(line, sizeof line, r)) printf("%s", line);
  printf("master saw %d %d %d status %d\n", strstr(got, "to the terminal\r\n") != 0, strstr(got, "typed\r\n") != 0, strstr(got, "by stdio\r\n") != 0, st);
  return 0;
}
