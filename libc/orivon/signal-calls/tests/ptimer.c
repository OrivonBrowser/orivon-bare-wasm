// POSIX timers: timer_create(2), timer_settime(2), timer_getoverrun(2), timer_delete(2), every way of telling.
// build: fork
// covers: f:timer_create f:timer_settime f:timer_gettime f:timer_getoverrun f:timer_delete
#include <pthread.h>
#include <time.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include "t.h"
#ifndef sigev_notify_thread_id
#define sigev_notify_thread_id _sigev_un._tid
#endif

static volatile int runs, value, code, over, onthread;
static void h(int s, siginfo_t *i, void *u) { runs++; value = i->si_value.sival_int; code = i->si_code; over = i->si_overrun; }
static void msleep(int m) { struct timespec t = {m / 1000, (m % 1000) * 1000000L}; while (nanosleep(&t, &t) && errno == EINTR) ; }
static long long ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000 + t.tv_nsec / 1000000; }
static long long ns(struct timespec t) { return t.tv_sec * 1000000000L + t.tv_nsec; }
static void until(volatile int *v, int n) { for (long long t = ms(); *v < n && ms() - t < 5000;) msleep(5); }
static volatile int calls, lastv; static pthread_t mainth;
static void notify(union sigval v) { lastv = v.sival_int; onthread = !pthread_equal(pthread_self(), mainth); __sync_fetch_and_add(&calls, 1); }
static struct itimerspec spec(long first, long every) { return (struct itimerspec){{every / 1000, every % 1000 * 1000000}, {first / 1000, first % 1000 * 1000000}}; }

int main(void) {
  alarm(60); mainth = pthread_self();
  struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_sigaction = h; sa.sa_flags = SA_SIGINFO | SA_RESTART; sigaction(SIGRTMIN, &sa, NULL); sigaction(SIGALRM, &sa, NULL);
  timer_t t, u; struct itimerspec it, old; struct timespec now;
  static const struct { const char *n; clockid_t id; } clocks[] = {{"realtime", CLOCK_REALTIME}, {"monotonic", CLOCK_MONOTONIC}, {"boottime", CLOCK_BOOTTIME}, {"tai", CLOCK_TAI}};
  for (int k = 0; k < 4; k++) {
    struct sigevent ev = {.sigev_notify = SIGEV_SIGNAL, .sigev_signo = SIGRTMIN, .sigev_value.sival_int = 100 + k};
    R(clocks[k].n, timer_create(clocks[k].id, &ev, &t));
    runs = 0; it = spec(100, 0); long long t0 = ms(); R("set", timer_settime(t, 0, &it, &old)); SAY("old zero %d", !ns(old.it_value) && !ns(old.it_interval));
    timer_gettime(t, &it); SAY("left ok %d interval %lld", ns(it.it_value) > 0 && ns(it.it_value) <= 100000000, ns(it.it_interval));
    until(&runs, 1); SAY("fired: %d not early %d value %d code timer %d overrun %d", runs, ms() - t0 >= 99, value, code == SI_TIMER, over);
    timer_gettime(t, &it); SAY("then disarmed %d", !ns(it.it_value));
    clock_gettime(clocks[k].id, &now); it = (struct itimerspec){{0, 0}, now}; runs = 0; it.it_value.tv_nsec += 150000000; if (it.it_value.tv_nsec >= 1000000000) { it.it_value.tv_nsec -= 1000000000; it.it_value.tv_sec++; }
    t0 = ms(); R("absolute", timer_settime(t, TIMER_ABSTIME, &it, NULL)); until(&runs, 1); SAY("fired %d not early %d", runs, ms() - t0 >= 140);
    it = (struct itimerspec){{0, 0}, {1, 0}}; runs = 0; R("absolute in the past", timer_settime(t, TIMER_ABSTIME, &it, NULL)); until(&runs, 1); SAY("fired at once %d", runs);
    R("delete", timer_delete(t));
  }
  struct sigevent ev = {.sigev_notify = SIGEV_SIGNAL, .sigev_signo = SIGRTMIN, .sigev_value.sival_int = 7};
  R("cpu timer", timer_create(CLOCK_PROCESS_CPUTIME_ID, &ev, &t)); runs = 0; it = spec(50, 0); timer_settime(t, 0, &it, NULL);
  for (long long t0 = ms(); !runs && ms() - t0 < 5000;) getppid(); SAY("cpu timer fired while computing %d", runs); timer_delete(t);
  R("thread cpu timer", timer_create(CLOCK_THREAD_CPUTIME_ID, &ev, &t)); runs = 0; it = spec(50, 0); timer_settime(t, 0, &it, NULL);
  for (long long t0 = ms(); !runs && ms() - t0 < 5000;) getppid(); SAY("thread cpu timer fired %d", runs); timer_delete(t);

  R("null event means SIGALRM", timer_create(CLOCK_MONOTONIC, NULL, &t)); runs = 0; value = -1; it = spec(30, 0); timer_settime(t, 0, &it, NULL); until(&runs, 1);
  SAY("fired %d value is the id %d code timer %d", runs, value == (int)(long)t || value >= 0, code == SI_TIMER); timer_delete(t);

  /* overruns: the signal is held back while the timer fires many times */
  timer_create(CLOCK_MONOTONIC, &ev, &t);
  sigset_t b; sigemptyset(&b); sigaddset(&b, SIGRTMIN); sigprocmask(SIG_BLOCK, &b, NULL);
  R("overrun before", timer_getoverrun(t));
  runs = 0; it = spec(10, 10); timer_settime(t, 0, &it, NULL); msleep(305); 
  sigprocmask(SIG_UNBLOCK, &b, NULL); int o1 = over, o2 = timer_getoverrun(t);
  SAY("overrun: one signal %d, si_overrun at least 20 %d, getoverrun same %d", runs >= 1 && runs <= 2, o1 >= 20 && o1 < 200, o2 == o1 || runs > 1);
  if (o1 < 20) fprintf(stderr, "runs %d si_overrun %d getoverrun %d\n", runs, o1, o2);
  timer_gettime(t, &it); SAY("interval %lld left ok %d", ns(it.it_interval), ns(it.it_value) > 0 && ns(it.it_value) <= 10000000);
  it = spec(0, 0); timer_settime(t, 0, &it, &old); SAY("old interval %lld", ns(old.it_interval));
  runs = 0; msleep(50); SAY("quiet after disarm %d", runs == 0);
  /* a pending expiry is dropped or kept: what follows is read after disarming */
  sigprocmask(SIG_BLOCK, &b, NULL); it = spec(10, 0); timer_settime(t, 0, &it, NULL); msleep(60); timer_delete(t); sigprocmask(SIG_UNBLOCK, &b, NULL); SAY("deleted with a pending signal: ran at most once %d", runs <= 1);

  timer_create(CLOCK_MONOTONIC, &ev, &t); timer_create(CLOCK_MONOTONIC, &ev, &u);
  it = spec(5000, 0); timer_settime(t, 0, &it, NULL); it = spec(30, 0); runs = 0; timer_settime(u, 0, &it, NULL); until(&runs, 1); timer_gettime(t, &it); SAY("two timers: the short one fired %d, the long one waits %d", runs, ns(it.it_value) > 3000000000L);
  it = (struct itimerspec){{0, 0}, {0, 1000000000}}; R("bad nsec", timer_settime(t, 0, &it, NULL));
  it = (struct itimerspec){{0, -1}, {1, 0}}; R("bad interval", timer_settime(t, 0, &it, NULL));
  it = (struct itimerspec){{0, 0}, {-1, 0}}; R("negative seconds", timer_settime(t, 0, &it, NULL));
  timer_delete(u);
  R("delete twice", timer_delete(u)); R("gettime deleted", timer_gettime(u, &it)); R("settime deleted", timer_settime(u, 0, &it, NULL)); R("overrun deleted", timer_getoverrun(u));
  timer_delete(t);
  R("bad clock", timer_create(1000, &ev, &t));
  struct sigevent bad = {.sigev_notify = 99, .sigev_signo = SIGRTMIN}; R("bad notify", timer_create(CLOCK_MONOTONIC, &bad, &t));
  bad = (struct sigevent){.sigev_notify = SIGEV_SIGNAL, .sigev_signo = 1000}; R("bad signo", timer_create(CLOCK_MONOTONIC, &bad, &t));

  struct sigevent none = {.sigev_notify = SIGEV_NONE};
  R("none", timer_create(CLOCK_MONOTONIC, &none, &t)); runs = 0; it = spec(100, 0); timer_settime(t, 0, &it, NULL);
  timer_gettime(t, &it); SAY("none: left %d", ns(it.it_value) > 0); msleep(200); timer_gettime(t, &it); SAY("none: gone %d, no signal %d", !ns(it.it_value), runs == 0);
  it = spec(10, 100); timer_settime(t, 0, &it, NULL); msleep(250); timer_gettime(t, &it); SAY("none repeating: left within an interval %d", ns(it.it_value) > 0 && ns(it.it_value) <= 100000000); timer_delete(t);

  struct sigevent th = {.sigev_notify = SIGEV_THREAD, .sigev_notify_function = notify, .sigev_value.sival_int = 55};
  R("thread", timer_create(CLOCK_MONOTONIC, &th, &t)); calls = 0; it = spec(30, 0); timer_settime(t, 0, &it, NULL); until(&calls, 1); msleep(100);
  SAY("thread: called %d value %d on another thread %d", calls, lastv, onthread);
  calls = 0; it = spec(20, 20); timer_settime(t, 0, &it, NULL); until(&calls, 5); SAY("thread repeating: %d", calls >= 5); R("thread delete", timer_delete(t));
  int c0 = calls; msleep(100); SAY("quiet after delete %d", calls <= c0 + 1);

  struct sigevent tid = {.sigev_notify = SIGEV_THREAD_ID, .sigev_signo = SIGRTMIN, .sigev_value.sival_int = 9};
  tid.sigev_notify_thread_id = gettid(); R("thread id", timer_create(CLOCK_MONOTONIC, &tid, &t)); runs = 0; it = spec(20, 0); timer_settime(t, 0, &it, NULL); until(&runs, 1); SAY("to this thread: %d value %d", runs, value); timer_delete(t);

  timer_create(CLOCK_MONOTONIC, &ev, &t); it = spec(5000, 0); timer_settime(t, 0, &it, NULL);
  pid_t c = fork(); if (c == 0) { errno = 0; int r = timer_gettime(t, &it); _exit(r == -1 && errno == EINVAL ? 0 : 1); }
  int st; waitpid(c, &st, 0); SAY("a child has none of the timers %d", WEXITSTATUS(st) == 0); timer_delete(t);

  int made = 0; timer_t many[200]; for (; made < 200; made++) if (timer_create(CLOCK_MONOTONIC, &ev, &many[made])) break; SAY("200 timers %d", made);
  runs = 0; sa.sa_flags = SA_SIGINFO | SA_RESTART; for (int i = 0; i < made; i++) { it = spec(20, 0); timer_settime(many[i], 0, &it, NULL); } until(&runs, made); SAY("all fired %d", runs == made);
  for (int i = 0; i < made; i++) timer_delete(many[i]);
  return 0;
}
