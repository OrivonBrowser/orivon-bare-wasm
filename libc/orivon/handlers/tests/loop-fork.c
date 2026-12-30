// build: fork
// limit: 90
// A handler that interrupted a loop with no call in it makes processes and saves its place, signal-safety(7), fork(2).
// covers: f:fork f:vfork f:waitpid f:setitimer f:sigsetjmp f:siglongjmp f:system
#include "t.h"

static volatile unsigned long spin;
static volatile sig_atomic_t runs, good, inner;
static sigjmp_buf outside, inside;

static int reap(pid_t c) { int st = -1; return c > 0 && waitpid(c, &st, 0) == c ? st : -1; }
/* The interrupted loop, whose sum must come out as if nothing had happened. */
static unsigned compute(int until) {
  unsigned a = 1, b = 0;
  double d = 0;
  while (runs < until) { a = a * 1103515245u + 12345; b ^= a; d += 0.5; spin++; if (d > 1e9) d = 0; }
  return (a & 1) + 2;
}

static void forks(int s) {
  int mine = 40 + runs % 8;
  pid_t c = fork();
  if (c == 0) _exit(mine);
  int st = reap(c);
  if (WIFEXITED(st) && WEXITSTATUS(st) == mine) good++;
  runs++;
}
static void execs(int s) {
  pid_t c = fork();
  if (c == 0) { execl("/bin/sh", "sh", "-c", "exit 9", (char *)0); _exit(1); }
  int st = reap(c);
  if (WIFEXITED(st) && WEXITSTATUS(st) == 9) good++;
  runs++;
}
static void vforks(int s) {
  volatile int here = 5;
  pid_t c = vfork();
  if (c == 0) { here = 6; _exit(11); }
  int st = reap(c);
  if (WIFEXITED(st) && WEXITSTATUS(st) == 11 && here == 6) good++;
  runs++;
}
static void shells(int s) { int st = system("exit 3"); if (WIFEXITED(st) && WEXITSTATUS(st) == 3) good++; runs++; }
static void deep(int n) { volatile char pad[100]; pad[0] = n; if (n) deep(n - 1); else siglongjmp(inside, 4); pad[1] = 0; }
static void jumps(int s) {
  volatile int back = 0;
  int r = sigsetjmp(inside, 1);
  if (r == 0) deep(10);
  if (r == 4 && ++back < 5) siglongjmp(inside, 4);
  if (back == 5) good++;
  runs++;
}
/* The child leaves the handler by a jump to where main saved its place, and goes on there. */
static void child_jumps(int s) {
  pid_t c = fork();
  if (c == 0) siglongjmp(outside, 77);
  int st = reap(c);
  if (WIFEXITED(st) && WEXITSTATUS(st) == 78) good++;
  runs++;
}
/* A handler that computes is interrupted in its turn, and both fork. */
static void second(int s) {
  pid_t c = fork();
  if (c == 0) {
    pid_t g = fork();
    if (g == 0) _exit(2);
    _exit(WEXITSTATUS(reap(g)) + 1);
  }
  if (WEXITSTATUS(reap(c)) == 3) inner++;
}
static void first(int s) {
  int before = inner;
  pid_t c = fork();
  if (c == 0) _exit(6);
  every(ITIMER_VIRTUAL, 3000, 0);
  while (inner == before) spin++;
  if (WEXITSTATUS(reap(c)) == 6) good++;
  runs++;
}
static void holds(int s) {
  volatile int again = 0;
  int r = sigsetjmp(inside, 1);
  if (r == 0) { on(SIGVTALRM, second, 0); again = 1; raise(SIGUSR2); }
  if (r == 6 && again) { good++; runs++; return; }
  every(ITIMER_REAL, 3000, 0);
  for (;;) spin++;
}
static void to_inside(int s) { siglongjmp(inside, 6); }

static void round_of(const char *what, void (*handler)(int), int rounds) {
  int whole = 0;
  runs = good = inner = 0;
  on(SIGALRM, handler, SA_RESTART);
  for (int i = 0; i < rounds; i++) { every(ITIMER_REAL, 2000, 0); whole += compute(i + 1) >= 2; }
  SAY("%s: ran %d, good %d, loops whole %d", what, (int)runs, (int)good, whole);
}

int main(void) {
  round_of("fork and _exit", forks, 40);
  round_of("fork and exec", execs, 5);
  round_of("vfork", vforks, 20);
  round_of("system", shells, 5);
  round_of("jumps inside the handler", jumps, 40);
  volatile int r = sigsetjmp(outside, 1);
  if (r == 77) { for (int i = 0; i < 1000; i++) spin++; pid_t c = fork(); if (c == 0) _exit(1); _exit(WEXITSTATUS(reap(c)) + 77); }
  round_of("a child that jumps out", child_jumps, 10);
  on(SIGVTALRM, second, 0);
  round_of("a handler in a handler", first, 10);
  SAY("the inner one ran %d", (int)inner);

  /* a jump out of a second handler into the first, which goes on, returns, and the loop with it */
  on(SIGUSR2, SIG_IGN, 0);
  on(SIGUSR1, holds, 0);
  runs = good = 0;
  for (int i = 0; i < 10; i++) {
    on(SIGALRM, to_inside, 0);
    timer_t t;
    struct sigevent ev;
    memset(&ev, 0, sizeof ev);
    ev.sigev_notify = SIGEV_SIGNAL;
    ev.sigev_signo = SIGUSR1;
    struct itimerspec at = {{0, 0}, {0, 2000000}};
    timer_create(CLOCK_MONOTONIC, &ev, &t);
    timer_settime(t, 0, &at, 0);
    compute(i + 1);
    timer_delete(t);
  }
  SAY("out of one handler into another: %d of %d", (int)good, (int)runs);

  /* and the first kind again after all that */
  round_of("again", forks, 5);
  return 0;
}
