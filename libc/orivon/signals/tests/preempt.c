// env: ORIVON_PREEMPT=1
// Signals to threads that only compute: none of them makes a call that would take them.
// covers: f:pthread_cancel f:pthread_join f:sigismember
#include <errno.h>
#include <pthread.h>
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>

static volatile sig_atomic_t hits, inner, depth;
static volatile unsigned long spin;
static sigjmp_buf env;

static void count(int s) { hits++; }
static void leave(int s) { siglongjmp(env, s); }
static void install(int sig, void (*fn)(int), int flags) {
  struct sigaction sa = {0};
  sa.sa_handler = fn; sa.sa_flags = flags;
  sigaction(sig, &sa, 0);
}
static void arm(int ms, int every) {
  struct itimerval it = {{0, every * 1000}, {0, ms * 1000}};
  setitimer(ITIMER_REAL, &it, 0);
}

/* The handler computes until the second signal interrupts it. */
static void outer(int s) { depth = 1; alarm(1); while (!inner) spin++; depth = 2; }
static void second(int s) { inner = depth; }

/* No loop anywhere: only the calls of it can take a signal. */
__attribute__((noinline)) static int mix(int a, int b) { return (a * 31 + 7) % 1000003 + b % 999983; }
static int recurse(int n) { return n < 2 ? (hits ? 500000 : n) : mix(recurse(n - 1), recurse(n - 2)); }

static void *computes(void *p) { while (!hits) spin++; return "saw it"; }
static void *async_thread(void *p) {
  pthread_setcanceltype(PTHREAD_CANCEL_ASYNCHRONOUS, 0);
  *(volatile int *)p = 1;
  for (;;) spin++;
  return 0;
}
static void cleaned(void *p) { puts("cleanup ran"); }
static void *async_cleanup(void *p) {
  pthread_cleanup_push(cleaned, 0);
  pthread_setcanceltype(PTHREAD_CANCEL_ASYNCHRONOUS, 0);
  *(volatile int *)p = 1;
  for (;;) spin++;
  pthread_cleanup_pop(0);
  return 0;
}
static pthread_spinlock_t spinlock;
static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
static volatile int in_thread, got_lock;
static void *spins_on_lock(void *p) { in_thread = 1; pthread_spin_lock(&spinlock); got_lock = 1; pthread_spin_unlock(&spinlock); return 0; }
static void *waits_on_mutex(void *p) { in_thread = 1; pthread_mutex_lock(&mutex); got_lock = 1; pthread_mutex_unlock(&mutex); return 0; }

static pthread_t waiter;
static void while_waiting(const char *name, void *(*fn)(void *)) {
  pthread_t t; hits = 0; in_thread = 0; got_lock = 0;
  pthread_create(&t, 0, fn, 0);
  waiter = t;
  while (!in_thread) spin++;
  usleep(50000);
  pthread_kill(t, SIGUSR1);
  while (!hits) spin++;
  printf("%s: handler ran while waiting %d, lock not yet had %d\n", name, hits, !got_lock);
}

int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  install(SIGALRM, count, 0);
  arm(100, 0); while (!hits) spin++;
  printf("alarm in a loop: %d\n", hits);

  hits = 0; arm(20, 20); while (hits < 10) spin++; arm(0, 0);
  printf("interval timer in a loop: %d\n", hits >= 10);

  install(SIGVTALRM, count, 0);
  hits = 0; struct itimerval v = {{0, 10000}, {0, 10000}}, none = {0};
  setitimer(ITIMER_VIRTUAL, &v, 0); while (hits < 5) spin++; setitimer(ITIMER_VIRTUAL, &none, 0);
  printf("cpu time timer: %d\n", hits >= 5);

  sigset_t block; sigemptyset(&block); sigaddset(&block, SIGALRM);
  hits = 0; sigprocmask(SIG_BLOCK, &block, 0); arm(50, 0);
  for (unsigned long i = 0; i < 200000000UL && !hits; i++) spin++;
  printf("blocked: %d\n", hits);
  sigprocmask(SIG_UNBLOCK, &block, 0);
  printf("unblocked: %d\n", hits);

  install(SIGALRM, leave, 0);
  for (int i = 0; i < 3; i++) {
    int s = sigsetjmp(env, 1);
    if (!s) { arm(50, 0); for (;;) spin++; }
    printf("siglongjmp out of a loop: %d\n", s);
  }
  sigset_t now; sigprocmask(0, 0, &now);
  printf("mask restored: %d\n", !sigismember(&now, SIGALRM));

  install(SIGUSR1, outer, 0); install(SIGALRM, second, 0);
  raise(SIGUSR1);
  printf("nested: inner saw depth %d, outer ended at %d\n", inner, depth);

  install(SIGALRM, count, 0);
  hits = 0; int quiet = recurse(34);
  arm(5, 0);
  int seen = recurse(34);
  printf("recursion with no loop: %d, seen inside %d\n", hits, seen != quiet);

  pthread_t t; void *out;
  install(SIGUSR1, count, 0);
  hits = 0; pthread_create(&t, 0, computes, 0); usleep(50000); pthread_kill(t, SIGUSR1); pthread_join(t, &out);
  printf("pthread_kill of a computing thread: %s %d\n", (char *)out, hits);

  volatile int ready = 0;
  pthread_create(&t, 0, async_thread, (void *)&ready); while (!ready) spin++;
  printf("cancel %d\n", pthread_cancel(t)); pthread_join(t, &out);
  printf("async cancel of a computing thread: %d\n", out == PTHREAD_CANCELED);
  ready = 0;
  pthread_create(&t, 0, async_cleanup, (void *)&ready); while (!ready) spin++;
  pthread_cancel(t); pthread_join(t, &out);
  printf("async cancel with cleanup: %d\n", out == PTHREAD_CANCELED);

  install(SIGUSR1, count, SA_RESTART);
  pthread_spin_init(&spinlock, 0); pthread_spin_lock(&spinlock);
  while_waiting("spin lock", spins_on_lock);
  pthread_spin_unlock(&spinlock);
  pthread_join(waiter, 0);
  pthread_mutex_lock(&mutex);
  while_waiting("mutex", waits_on_mutex);
  pthread_mutex_unlock(&mutex);
  pthread_join(waiter, 0);
  printf("got the mutex after: %d\n", got_lock);
  return 0;
}
