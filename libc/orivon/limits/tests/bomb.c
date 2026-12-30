// covers: l:27 f:fork f:wait f:kill
// build: fork
// limit: 200
// linux: no, Linux's own limit on processes is far higher
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/wait.h>
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
// Every process forks as often as it is let to, for a while, then collects what it made.
static void bomb(double until, volatile long *born, volatile long *refused, int depth) {
  while (now() < until) {
    pid_t p = fork();
    if (p == 0) { __sync_fetch_and_add(born, 1); if (depth < 6) bomb(now() + 0.05, born, refused, depth + 1); _exit(0); }
    if (p < 0) { if (errno != EAGAIN) __sync_fetch_and_add(refused, 1); usleep(2000); }
    while (waitpid(-1, 0, WNOHANG) > 0) ;
  }
  while (wait(0) > 0 || errno == EINTR) ;
}
int main(int argc, char **argv) {
  setvbuf(stdout, 0, _IOLBF, 0);
  int seconds = argc > 1 ? atoi(argv[1]) : 20;
  volatile long *c = mmap(0, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  bomb(now() + seconds, &c[0], &c[1], 0);
  fprintf(stderr, "born %ld\n", c[0]);
  printf("born over 100 %d, other errors %ld\n", c[0] > 100, c[1]);
  printf("none left %d\n", wait(0) < 0 && errno == ECHILD);
  int made = 0; for (int i = 0; i < 40; i++) { pid_t p = fork(); if (p == 0) { pause(); _exit(0); } if (p > 0) made++; }
  printf("after: 40 at once %d\n", made);
  signal(SIGTERM, SIG_IGN); kill(0, SIGTERM); printf("group signalled\n");
  signal(SIGTERM, SIG_DFL);
  return 0;
}
