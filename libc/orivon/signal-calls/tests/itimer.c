// setitimer(2), getitimer(2), alarm(2), ualarm(3).
// build: fork
// covers: f:setitimer f:getitimer f:alarm f:ualarm b:55 b:56
#include <time.h>
#include <sys/time.h>
#include <sys/wait.h>
#include "t.h"

static volatile int runs[65];
static void h(int s) { runs[s]++; }
static long long ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000 + t.tv_nsec / 1000000; }
static void msleep(int m) { struct timespec t = {m / 1000, (m % 1000) * 1000000L}; while (nanosleep(&t, &t) && errno == EINTR) ; }
static long long us(struct timeval v) { return v.tv_sec * 1000000 + v.tv_usec; }
static void waitfor(int sig, int n) { sigset_t b, old, none; sigemptyset(&b); sigaddset(&b, sig); sigemptyset(&none); sigprocmask(SIG_BLOCK, &b, &old); while (runs[sig] < n) sigsuspend(&none); sigprocmask(SIG_SETMASK, &old, NULL); }

int main(int argc, char **argv) {
  if (argc > 1) { /* after exec: the timer is still there */
    struct itimerval it; getitimer(ITIMER_REAL, &it); SAY("after exec: armed %d", us(it.it_value) > 0 && us(it.it_value) <= 30000000);
    SAY("after exec: alarm left %d", alarm(0) > 0); return 0;
  }
  signal(SIGALRM, h); signal(SIGVTALRM, h); signal(SIGPROF, h);
  struct itimerval it, old; long long t0;
  R("get", getitimer(ITIMER_REAL, &it)); SAY("unset: %lld %lld", us(it.it_value), us(it.it_interval));
  t0 = ms(); it = (struct itimerval){{0, 0}, {0, 200000}}; R("set once", setitimer(ITIMER_REAL, &it, &old)); SAY("old %lld %lld", us(old.it_value), us(old.it_interval));
  getitimer(ITIMER_REAL, &it); SAY("running: left ok %d interval %lld", us(it.it_value) > 0 && us(it.it_value) <= 200000, us(it.it_interval));
  waitfor(SIGALRM, 1); SAY("fired after long enough %d", ms() - t0 >= 199);
  msleep(300); SAY("once only %d", runs[SIGALRM]); getitimer(ITIMER_REAL, &it); SAY("then unset %lld", us(it.it_value));

  runs[SIGALRM] = 0; t0 = ms(); it = (struct itimerval){{0, 50000}, {0, 100000}}; setitimer(ITIMER_REAL, &it, NULL);
  waitfor(SIGALRM, 5); long long took = ms() - t0; SAY("five firings, not early %d, not very late %d", took >= 295, took < 2000);
  getitimer(ITIMER_REAL, &it); SAY("interval kept %lld", us(it.it_interval));
  it = (struct itimerval){{0, 0}, {0, 0}}; setitimer(ITIMER_REAL, &it, &old); SAY("stopped: old interval %lld", us(old.it_interval)); int was = runs[SIGALRM]; msleep(200); SAY("no more %d", runs[SIGALRM] == was);

  /* a zero value stops it whatever the interval */
  runs[SIGALRM] = 0; it = (struct itimerval){{0, 10000}, {0, 0}}; setitimer(ITIMER_REAL, &it, NULL); msleep(100); getitimer(ITIMER_REAL, &it); SAY("value 0: ran %d left %lld", runs[SIGALRM], us(it.it_value));
  it = (struct itimerval){{0, 0}, {100000000, 0}}; R("very long", setitimer(ITIMER_REAL, &it, NULL)); getitimer(ITIMER_REAL, &it); SAY("very long left %d", it.it_value.tv_sec > 99999000);
  it = (struct itimerval){{0, 0}, {0, 1}}; runs[SIGALRM] = 0; R("one microsecond", setitimer(ITIMER_REAL, &it, NULL)); waitfor(SIGALRM, 1); SAY("fired %d", runs[SIGALRM]);
  it = (struct itimerval){{0, 0}, {0, 1000000}}; R("usec too big", setitimer(ITIMER_REAL, &it, NULL));
  it = (struct itimerval){{0, 0}, {0, -1}}; R("usec negative", setitimer(ITIMER_REAL, &it, NULL));
  R("which 3", setitimer(3, &it, NULL)); R("get which -1", getitimer(-1, &it));

  runs[SIGVTALRM] = 0; it = (struct itimerval){{0, 0}, {0, 100000}}; R("virtual", setitimer(ITIMER_VIRTUAL, &it, NULL));
  for (t0 = ms(); !runs[SIGVTALRM] && ms() - t0 < 5000; ) getppid(); SAY("virtual fired while computing %d", runs[SIGVTALRM]);
  runs[SIGPROF] = 0; it = (struct itimerval){{0, 20000}, {0, 20000}}; R("prof", setitimer(ITIMER_PROF, &it, NULL));
  for (t0 = ms(); runs[SIGPROF] < 5 && ms() - t0 < 5000; ) getppid(); SAY("prof fired five times %d", runs[SIGPROF] >= 5);
  it = (struct itimerval){{0, 0}, {0, 0}}; setitimer(ITIMER_PROF, &it, NULL);

  R("alarm none", alarm(0));
  R("alarm 10", alarm(10)); unsigned left = alarm(20); SAY("left of the first: 10 %d", left == 10);
  msleep(1100); left = alarm(5); SAY("after a second: 19 %d", left == 19 || left == 18);
  getitimer(ITIMER_REAL, &it); SAY("same timer as setitimer %d", us(it.it_value) > 4000000 && us(it.it_value) <= 5000000 && !us(it.it_interval));
  it = (struct itimerval){{0, 0}, {0, 200000}}; setitimer(ITIMER_REAL, &it, NULL); left = alarm(0); SAY("alarm sees setitimer, rounded up: %u", left);
  runs[SIGALRM] = 0; msleep(400); SAY("cancelled %d", runs[SIGALRM] == 0);
  t0 = ms(); alarm(1); waitfor(SIGALRM, 1); took = ms() - t0; SAY("alarm 1: not early %d not late %d", took >= 995, took < 2500);

  runs[SIGALRM] = 0; t0 = ms(); R("ualarm once", ualarm(150000, 0)); waitfor(SIGALRM, 1); SAY("after long enough %d", ms() - t0 >= 149); msleep(300); SAY("once %d", runs[SIGALRM]);
  runs[SIGALRM] = 0; ualarm(50000, 50000); waitfor(SIGALRM, 4); unsigned u = ualarm(0, 0); SAY("repeats %d, left ok %d", runs[SIGALRM] >= 4, u > 0 && u <= 50000);
  R("ualarm none", ualarm(0, 0));

  /* a program that computes and asks the system something now and then hears it */
  runs[SIGALRM] = 0; alarm(1); for (t0 = ms(); !runs[SIGALRM] && ms() - t0 < 5000; ) getppid(); SAY("busy with calls: heard %d", runs[SIGALRM]);

  int st; pid_t c;
  alarm(30);
  c = fork(); if (c == 0) { getitimer(ITIMER_REAL, &it); _exit(us(it.it_value) == 0 && alarm(0) == 0 ? 0 : 1); }
  waitpid(c, &st, 0); SAY("child starts with no timer %d", WEXITSTATUS(st) == 0);
  c = fork(); if (c == 0) { alarm(30); execl("/proc/self/exe", argv[0], "again", (char *)0); _exit(1); }
  waitpid(c, &st, 0); SAY("exec %d", WEXITSTATUS(st));
  getitimer(ITIMER_REAL, &it); SAY("parent's still runs %d", us(it.it_value) > 0); alarm(0);

  c = fork(); if (c == 0) { signal(SIGALRM, SIG_DFL); alarm(1); volatile unsigned long x = 0; for (;;) x++; }
  t0 = ms(); waitpid(c, &st, 0); SAY("alarm ends a program that only computes: %d", WIFSIGNALED(st) && WTERMSIG(st) == SIGALRM);
  c = fork(); if (c == 0) { signal(SIGALRM, SIG_DFL); alarm(1); for (;;) getppid(); }
  t0 = ms(); waitpid(c, &st, 0); SAY("and one that calls: %d within 3 s %d", WIFSIGNALED(st) && WTERMSIG(st) == SIGALRM, ms() - t0 < 3000);
  c = fork(); if (c == 0) { signal(SIGALRM, SIG_DFL); alarm(1); int p[2]; pipe(p); char ch; read(p[0], &ch, 1); _exit(1); }
  waitpid(c, &st, 0); SAY("and one that waits: %d", WIFSIGNALED(st) && WTERMSIG(st) == SIGALRM);
  return 0;
}
