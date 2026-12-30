// covers: b:24 b:25 f:getrlimit f:setrlimit f:prlimit l:26
// limit: 250
// build: fork
#define _GNU_SOURCE
#include <errno.h>
#include "en.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <poll.h>
#include <spawn.h>
#include <sys/wait.h>

static const char *e(int r) { return r >= 0 ? "ok" : en(errno); }
static int fds[20000];

int main(int argc, char **argv) {
  setvbuf(stdout, 0, _IOLBF, 0);
  struct rlimit l, was;
  getrlimit(RLIMIT_NOFILE, &was);
  printf("soft>=256 %d hard>=soft %d\n", was.rlim_cur >= 256, was.rlim_max >= was.rlim_cur);
  l = was; l.rlim_cur = 300; printf("set 300: %s\n", e(setrlimit(RLIMIT_NOFILE, &l)));
  getrlimit(RLIMIT_NOFILE, &l); printf("read %d sysconf %ld tablesize %d\n", (int)l.rlim_cur, sysconf(_SC_OPEN_MAX), getdtablesize());
  int f = open("/tmp/limfds", O_CREAT | O_TRUNC | O_RDWR, 0600); write(f, "x", 1); close(f);
  int n = 0, r;
  while ((r = open("/tmp/limfds", O_RDONLY)) >= 0) fds[n++] = r;
  printf("opened %d last %d then %s\n", n, fds[n - 1], en(errno));
  int p[2];
  printf("pipe: %s\n", e(pipe(p)));
  printf("socket: %s\n", e(socket(AF_INET, SOCK_STREAM, 0)));
  printf("socketpair: %s\n", e(socketpair(AF_UNIX, SOCK_STREAM, 0, p)));
  printf("epoll: %s\n", e(epoll_create1(0)));
  printf("eventfd: %s\n", e(eventfd(0, 0)));
  printf("dup: %s\n", e(dup(0)));
  printf("dupfd: %s\n", e(fcntl(0, F_DUPFD, 0)));
  printf("dupfd300: %s\n", e(fcntl(0, F_DUPFD, 300)));
  printf("dup2 300: %s\n", e(dup2(0, 300)));
  printf("dup2 299: %d\n", dup2(0, 299));
  FILE *s = fopen("/tmp/limfds", "r"); printf("fopen: %s\n", s ? "ok" : en(errno));
  close(fds[0]); printf("pipe one free: %s\n", e(pipe(p)));
  r = open("/tmp/limfds", O_RDONLY); printf("open one free: %d\n", r == fds[0]);
  /* every file still reads */
  int bad = 0; char c;
  for (int i = 1; i < n - 1; i++) if (pread(fds[i], &c, 1, 0) != 1 || c != 'x') bad++;
  printf("bad reads %d\n", bad);
  for (int i = 0; i < n; i++) close(fds[i]);
  close(299);
  printf("after: %s\n", e(open("/tmp/limfds", O_RDONLY)));
  closefrom(3);
  /* lower the limit below an open descriptor */
  r = open("/tmp/limfds", O_RDONLY); dup2(r, 200);
  l.rlim_cur = 100; setrlimit(RLIMIT_NOFILE, &l);
  printf("high still reads %d\n", pread(200, &c, 1, 0) == 1);
  printf("dup2 to 150: %s\n", e(dup2(r, 150)));
  closefrom(3);
  l.rlim_cur = was.rlim_max + 1; l.rlim_max = was.rlim_max; printf("soft>hard: %s\n", e(setrlimit(RLIMIT_NOFILE, &l)));
  l.rlim_cur = 0; printf("zero: %s\n", e(setrlimit(RLIMIT_NOFILE, &l)));
  printf("open at 0: %s\n", e(open("/tmp/limfds", O_RDONLY)));
  l.rlim_cur = 4000; printf("4000: %s\n", e(setrlimit(RLIMIT_NOFILE, &l)));
  n = 0; while (n < 3000 && (r = open("/tmp/limfds", O_RDONLY)) >= 0) fds[n++] = r;
  printf("opened %d\n", n);
  bad = 0; for (int i = 0; i < n; i++) if (pread(fds[i], &c, 1, 0) != 1 || c != 'x') bad++;
  printf("bad reads %d\n", bad);
  struct pollfd *pf = calloc(n, sizeof *pf); for (int i = 0; i < n; i++) pf[i] = (struct pollfd){fds[i], POLLIN, 0};
  printf("poll %d\n", poll(pf, n, 0));
  fflush(stdout); pid_t pid = fork();
  if (pid == 0) { int b = 0; for (int i = 0; i < n; i++) if (pread(fds[i], &c, 1, 0) != 1) b++; printf("child bad %d\n", b); fflush(stdout); _exit(0); }
  int st; waitpid(pid, &st, 0); printf("child %d\n", WEXITSTATUS(st));
  for (int i = 0; i < n; i++) close(fds[i]);
  l = was; printf("restore: %s\n", e(setrlimit(RLIMIT_NOFILE, &l)));
  unlink("/tmp/limfds");
  return 0;
}
