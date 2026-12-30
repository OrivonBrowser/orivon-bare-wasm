// Old time limits: SIGALRM's handler leaves a read, a computation, a sleep, a lock of stdio's by siglongjmp, setjmp(3).
// limit: 120
// covers: f:alarm f:sigsetjmp f:siglongjmp f:setitimer f:read f:select f:poll
#include "t.h"
#include <poll.h>
#include <sys/select.h>
#define ROUNDS 1000
#ifndef EACH
#define EACH 500
#endif

static sigjmp_buf out;
static volatile sig_atomic_t ran;
static volatile unsigned long spin;
static void late(int s) { ran++; siglongjmp(out, s); }
static int blocked(int s) { sigset_t m; sigprocmask(SIG_BLOCK, NULL, &m); return sigismember(&m, s); }
static int p[2];
static void reads(void) { char c; read(p[0], &c, 1); }
static void sleeps(void) { struct timespec t = {5, 0}; nanosleep(&t, NULL); }
static void computes(void) { for (;;) spin++; }
static int fib(int n) { return n < 2 ? n : fib(n - 1) + fib(n - 2); }
static void recurses(void) { for (;;) spin += fib(20); }
static void selects(void) { fd_set f; FD_ZERO(&f); FD_SET(p[0], &f); select(p[0] + 1, &f, 0, 0, 0); }
static void polls(void) { struct pollfd f = {p[0], POLLIN, 0}; poll(&f, 1, -1); }
static void waits(void) { sigset_t none; sigemptyset(&none); sigsuspend(&none); }
static void copies(void) { static char a[1 << 20], b[1 << 20]; for (;;) { memcpy(a, b, sizeof a); spin += a[spin & 0xffff]; } }

static void limit(const char *what, void (*f)(void), int rounds) {
  volatile int left = 0, returned = 0, held = 0;
  volatile long sum = 0;
  ran = 0;
  for (volatile int i = 0; i < rounds; i++) {
    int r = sigsetjmp(out, 1);
    if (r == 0) { every(ITIMER_REAL, EACH, 0); f(); returned++; }
    else if (r == SIGALRM) left++;
    held += blocked(SIGALRM);
    sum += i;
  }
  SAY("%s: left %d returned %d ran %d still blocked %d sum %ld", what, left, returned, (int)ran, held, sum);
}

int main(void) {
  pipe(p);
  on(SIGALRM, late, 0);
  limit("read", reads, ROUNDS);
  limit("sleep", sleeps, ROUNDS);
  limit("select", selects, 200);
  limit("poll", polls, 200);
  limit("sigsuspend", waits, 200);
  limit("a loop", computes, ROUNDS);
  limit("recursion", recurses, ROUNDS);
  limit("memcpy", copies, 200);
  on(SIGALRM, late, SA_RESTART);
  limit("read, restarted", reads, 200);
  on(SIGALRM, late, SA_NODEFER);
  limit("read, not deferred", reads, 200);
  /* the pipe still works, and so do the streams */
  char c = 0; write(p[1], "k", 1); read(p[0], &c, 1);
  SAY("the pipe: %c", c);
  signal(SIGALRM, SIG_DFL);
  /* alarm(1) as a whole second's limit */
  on(SIGALRM, late, 0);
  if (sigsetjmp(out, 1) == 0) { alarm(1); computes(); }
  SAY("alarm(1) out of a loop; alarm(0) says %u", alarm(0));
  return 0;
}
