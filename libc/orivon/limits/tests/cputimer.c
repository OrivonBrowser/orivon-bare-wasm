// ITIMER_VIRTUAL and ITIMER_PROF count processor time: a program that sleeps gets neither, one that computes does.
// covers: f:setitimer f:getitimer
// build: fork
// limit: 60
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/time.h>
static volatile int got_v, got_p;
static void h(int s) { if (s == SIGVTALRM) got_v++; else got_p++; }
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  signal(SIGVTALRM, h); signal(SIGPROF, h);
  struct itimerval it = {{0, 0}, {0, 300000}};
  setitimer(ITIMER_VIRTUAL, &it, 0);
  setitimer(ITIMER_PROF, &it, 0);
  struct timespec t = {1, 0}; while (nanosleep(&t, &t)) ;
  printf("after a second asleep: virtual %d prof %d\n", got_v, got_p);
  struct itimerval left; getitimer(ITIMER_VIRTUAL, &left);
  printf("time left over half %d\n", left.it_value.tv_sec == 0 && left.it_value.tv_usec > 150000);
  volatile unsigned long sink = 0;
  double start = now();
  while ((!got_v || !got_p) && now() - start < 20) { for (int i = 0; i < 100000; i++) sink += i; getppid(); }
  printf("after computing: virtual %d prof %d\n", got_v, got_p);
  return 0;
}
