#include <errno.h>
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#define SAY(...) (printf(__VA_ARGS__), putchar('\n'), fflush(stdout))
static inline void on(int s, void (*f)(int), int flags) {
  struct sigaction sa;
  memset(&sa, 0, sizeof sa);
  sa.sa_handler = f;
  sa.sa_flags = flags;
  sigaction(s, &sa, NULL);
}
static inline void every(int which, long us, int again) {
  struct itimerval it = {{0, again ? us : 0}, {0, us}};
  setitimer(which, &it, NULL);
}
