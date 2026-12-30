// covers: w:fd_pipe w:sock_pair o:F_GETPIPE_SZ o:F_SETPIPE_SZ
// build: fork
#define _GNU_SOURCE
#include <errno.h>
#include "en.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <poll.h>
#include <limits.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <sys/ioctl.h>
static char buf[1 << 22];
static long fill(int fd) { long t = 0, r; while ((r = write(fd, buf, 4096)) > 0) t += r; return t; }
static long drain(int fd) { long t = 0, r; while ((r = read(fd, buf, sizeof buf)) > 0) t += r; return t; }
int main(void) {
  int p[2]; pipe2(p, O_NONBLOCK);
  printf("sz %d\n", fcntl(p[1], F_GETPIPE_SZ));
  long n = fill(p[1]); printf("holds %ld %s\n", n, en(errno));
  int q; ioctl(p[0], FIONREAD, &q); printf("fionread %d\n", q);
  struct pollfd pf = {p[1], POLLOUT, 0}; printf("pollout full %d\n", poll(&pf, 1, 0));
  printf("drained %ld\n", drain(p[0]));
  int sr = fcntl(p[1], F_SETPIPE_SZ, 4096); printf("set 4096 %d get %d\n", sr, fcntl(p[0], F_GETPIPE_SZ));
  printf("holds %ld\n", fill(p[1])); drain(p[0]);
  printf("set 1 %d\n", fcntl(p[1], F_SETPIPE_SZ, 1));
  printf("set 100000 %d\n", fcntl(p[1], F_SETPIPE_SZ, 100000));
  printf("set 1M %d\n", fcntl(p[1], F_SETPIPE_SZ, 1 << 20));
  printf("holds %ld\n", fill(p[1]));
  int r = fcntl(p[1], F_SETPIPE_SZ, 4096); printf("shrink full %d %s\n", r, r < 0 ? en(errno) : "ok"); drain(p[0]);
  r = fcntl(p[1], F_SETPIPE_SZ, 1 << 21); printf("set 2M %d %s\n", r, r < 0 ? en(errno) : "ok");
  /* one write bigger than the pipe, nonblocking: partial */
  fcntl(p[1], F_SETPIPE_SZ, 65536);
  printf("big write %ld\n", (long)write(p[1], buf, 200000)); drain(p[0]);
  write(p[1], buf, 65536 - 100);
  r = write(p[1], buf, 200); printf("atomic 200 into 100: %d %s\n", r, r < 0 ? en(errno) : "ok"); drain(p[0]);
  close(p[0]); close(p[1]);
  /* 200 pipes all full: the family's buffer */
  static int ps[200][2]; long total = 0; int short_ones = 0;
  for (int i = 0; i < 200; i++) { pipe2(ps[i], O_NONBLOCK); long h = fill(ps[i][1]); total += h; if (h < 4096) short_ones++; }
  printf("200 pipes: %ld MiB, under 4096: %d\n", total >> 20, short_ones);
  for (int i = 0; i < 200; i++) { drain(ps[i][0]); close(ps[i][0]); close(ps[i][1]); }
  int s[2]; socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0, s);
  n = fill(s[1]); printf("sockpair holds >=65536 %d\n", n >= 65536); printf("drained same %d\n", drain(s[0]) == n);
  close(s[0]); close(s[1]);
  /* a blocking write of 4 MiB with a slow reader in another process */
  pipe(p); fflush(stdout);
  if (fork() == 0) { close(p[1]); long t = 0, k; while ((k = read(p[0], buf, 1000)) > 0) t += k; printf("reader got %ld\n", t); fflush(stdout); _exit(0); }
  close(p[0]); for (int i = 0; i < 1 << 22; i++) buf[i] = i;
  printf("blocking write %ld\n", (long)write(p[1], buf, 1 << 22)); close(p[1]); wait(0);
  return 0;
}
