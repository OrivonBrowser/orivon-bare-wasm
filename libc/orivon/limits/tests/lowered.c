// A program's own lowered limits: processes, descriptors, queued signals. At the limit the call fails; raised again, it works.
// covers: f:setrlimit f:getrlimit b:25
// build: fork
// limit: 60
// linux: no, an ordinary user's process count also includes processes outside the test
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include "en.h"
static const char *e(long r) { return r >= 0 ? "ok" : en(errno); }
int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  struct rlimit was, l;
  getrlimit(RLIMIT_NPROC, &was);
  l = was; l.rlim_cur = 6;
  printf("nproc 6: %s\n", e(setrlimit(RLIMIT_NPROC, &l)));
  pid_t kid[20]; int made = 0; const char *why = "none";
  for (int i = 0; i < 20; i++) {
    pid_t p = fork();
    if (p == 0) { pause(); _exit(0); }
    if (p < 0) { why = en(errno); break; }
    kid[made++] = p;
  }
  printf("children %d then %s\n", made, why);
  for (int i = 0; i < made; i++) kill(kid[i], SIGKILL);
  while (wait(0) > 0) ;
  pid_t p = fork(); if (p == 0) _exit(0);
  printf("after: %s\n", p > 0 ? "ok" : en(errno));
  while (wait(0) > 0) ;
  setrlimit(RLIMIT_NPROC, &was);
  getrlimit(RLIMIT_NOFILE, &was);
  l = was; l.rlim_cur = 16; setrlimit(RLIMIT_NOFILE, &l);
  int fd, n = 0; while ((fd = open("/dev/null", O_RDONLY)) >= 0) n++;
  printf("fds opened %d then %s\n", n, en(errno));
  int two[2]; printf("pipe: %s\n", e(pipe(two)));
  printf("socket: %s\n", e(socket(AF_INET, SOCK_STREAM, 0)));
  printf("dup: %s\n", e(dup(0)));
  printf("dup2 above: %s\n", e(dup2(0, 16)));
  printf("F_DUPFD above: %s\n", e(fcntl(0, F_DUPFD, 16)));
  l.rlim_cur = 64; setrlimit(RLIMIT_NOFILE, &l);
  printf("raised: %s\n", e(dup2(0, 63)));
  setrlimit(RLIMIT_NOFILE, &was);
  for (int i = 3; i < 64; i++) close(i);
  sigset_t m; sigemptyset(&m); sigaddset(&m, SIGRTMIN); sigprocmask(SIG_BLOCK, &m, 0);
  getrlimit(RLIMIT_SIGPENDING, &was);
  l = was; l.rlim_cur = 5; setrlimit(RLIMIT_SIGPENDING, &l);
  n = 0; while (n < 100 && sigqueue(getpid(), SIGRTMIN, (union sigval){.sival_int = n}) == 0) n++;
  printf("queued %d then %s\n", n, n < 100 ? en(errno) : "none");
  struct timespec none = {0, 0}; int got = 0; while (sigtimedwait(&m, 0, &none) > 0) got++;
  printf("taken %d, again: %s\n", got, e(sigqueue(getpid(), SIGRTMIN, (union sigval){0})));
  return 0;
}
