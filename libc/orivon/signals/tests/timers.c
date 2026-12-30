// build: fork
// covers: f:alarm f:clock_gettime f:fork f:getitimer f:setitimer f:signal f:timer_create f:timer_delete f:timer_getoverrun f:timer_gettime
// covers: f:timer_settime f:ualarm f:waitpid
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
static volatile int hits, last_code, last_value, threads;
static void on(int s, siginfo_t *si, void *u) { hits++; last_code = si->si_code; last_value = si->si_value.sival_int; }
static void plain(int s) { hits++; }
static void thread_fn(union sigval v) { __sync_fetch_and_add(&threads, v.sival_int); }
static void spin(int ms) { struct timespec t = { ms / 1000, (ms % 1000) * 1000000L }; while (nanosleep(&t, &t)) ; }
static void wait_for(volatile int *v, int n) { for (int i = 0; i < 200 && *v < n; i++) spin(10); }
int main(void) {
  struct sigaction sa = {0}; sa.sa_sigaction = on; sa.sa_flags = SA_SIGINFO; sigaction(SIGRTMIN, &sa, 0);
  timer_t t; struct sigevent ev = {0}; ev.sigev_notify = SIGEV_SIGNAL; ev.sigev_signo = SIGRTMIN; ev.sigev_value.sival_int = 9;
  printf("create %d\n", timer_create(CLOCK_MONOTONIC, &ev, &t));
  struct itimerspec it = { {0, 0}, {0, 100000000} }, now;
  printf("settime %d\n", timer_settime(t, 0, &it, 0));
  timer_gettime(t, &now); printf("running %d\n", now.it_value.tv_nsec > 0 && now.it_value.tv_nsec <= 100000000);
  wait_for(&hits, 1); printf("hit %d code %d value %d\n", hits, last_code == SI_TIMER, last_value);
  timer_gettime(t, &now); printf("done %d %d\n", (int)now.it_value.tv_sec, (int)now.it_value.tv_nsec);
  it.it_interval.tv_nsec = 50000000; hits = 0; timer_settime(t, 0, &it, 0); wait_for(&hits, 4); printf("repeats %d\n", hits >= 4);
  sigset_t set; sigemptyset(&set); sigaddset(&set, SIGRTMIN); sigprocmask(SIG_BLOCK, &set, 0); spin(300); hits = 0; sigprocmask(SIG_UNBLOCK, &set, 0);
  printf("blocked then %d overrun %d\n", hits, timer_getoverrun(t) >= 2);
  struct itimerspec stop = {0}; timer_settime(t, 0, &stop, &now); printf("old interval %d\n", now.it_interval.tv_nsec == 50000000);
  struct timespec base; clock_gettime(CLOCK_MONOTONIC, &base); it.it_interval.tv_nsec = 0; it.it_value = base; hits = 0;
  timer_settime(t, TIMER_ABSTIME, &it, 0); wait_for(&hits, 1); printf("absolute past %d\n", hits);
  it.it_value.tv_nsec = 2000000000; int bad = timer_settime(t, 0, &it, 0); printf("bad %d %d\n", bad, errno == EINVAL);
  printf("delete %d\n", timer_delete(t)); bad = timer_delete(t); printf("gone %d %d\n", bad, errno == EINVAL);
  ev.sigev_notify = SIGEV_NONE; timer_create(CLOCK_REALTIME, &ev, &t); it.it_value.tv_sec = 5; it.it_value.tv_nsec = 0; timer_settime(t, 0, &it, 0);
  timer_gettime(t, &now); printf("none %d\n", now.it_value.tv_sec >= 4); timer_delete(t);
  memset(&ev, 0, sizeof ev); ev.sigev_notify = SIGEV_THREAD; ev.sigev_notify_function = thread_fn; ev.sigev_value.sival_int = 1;
  printf("thread %d\n", timer_create(CLOCK_REALTIME, &ev, &t));
  it.it_value.tv_sec = 0; it.it_value.tv_nsec = 50000000; it.it_interval.tv_nsec = 50000000; timer_settime(t, 0, &it, 0);
  wait_for(&threads, 3); printf("thread ran %d\n", threads >= 3); timer_delete(t); spin(150); int n = threads; spin(150); printf("stopped %d\n", n == threads);
  signal(SIGALRM, plain); signal(SIGVTALRM, plain); signal(SIGPROF, plain);
  hits = 0; printf("alarm %u\n", alarm(10)); printf("alarm again %u\n", alarm(0));
  alarm(1); spin(1200); printf("alarm fired %d\n", hits);
  hits = 0; ualarm(50000, 50000); wait_for(&hits, 2); printf("ualarm %d\n", hits >= 2); ualarm(0, 0);
  struct itimerval iv = { {0, 20000}, {0, 20000} }, got;
  for (int which = 0; which < 3; which++) {
    hits = 0; printf("setitimer %d %d", which, setitimer(which, &iv, 0));
    getitimer(which, &got); printf(" interval %d", (int)got.it_interval.tv_usec);
    for (volatile long i = 0; hits < 2 && i < 2000000000L; i++) if (!(i & 0xfffff)) getpid(), clock_gettime(CLOCK_MONOTONIC, &base);
    printf(" fired %d\n", hits >= 2);
    struct itimerval z = {0}; setitimer(which, &z, &got);
  }
  bad = setitimer(7, &iv, 0); printf("bad which %d %d\n", bad, errno == EINVAL);
  /* fork drops them */
  alarm(5); fflush(stdout); pid_t c = fork(); if (!c) { printf("child alarm %u\n", alarm(0)); fflush(stdout); _exit(0); }
  waitpid(c, 0, 0); printf("parent alarm kept %d\n", alarm(0) >= 4);
  fflush(stdout); c = fork(); if (!c) { signal(SIGALRM, SIG_DFL); alarm(1); for (;;) spin(100); }
  int st; waitpid(c, &st, 0); printf("default alarm kills %d\n", WIFSIGNALED(st) && WTERMSIG(st) == SIGALRM);
  return 0;
}
