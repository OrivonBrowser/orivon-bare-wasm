// Condition variables: every clock, timeouts, wake-ups counted under 64 threads.
// covers: f:pthread_cond_init f:pthread_cond_destroy f:pthread_cond_wait f:pthread_cond_timedwait f:pthread_cond_signal f:pthread_cond_broadcast
// covers: f:pthread_condattr_init f:pthread_condattr_destroy f:pthread_condattr_setclock f:pthread_condattr_getclock f:pthread_condattr_setpshared f:pthread_condattr_getpshared
#include <pthread.h>
#include <errno.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <string.h>
static const char *E(int e) { switch (e) { case 0: return "0"; case EINVAL: return "EINVAL"; case EBUSY: return "EBUSY"; case EPERM: return "EPERM"; case ETIMEDOUT: return "ETIMEDOUT"; case ENOTSUP: return "ENOTSUP"; } static char b[16]; sprintf(b, "errno%d", e); return b; }
#define P(l, x) printf(l " %s\n", E(x))
static pthread_mutex_t M = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t C = PTHREAD_COND_INITIALIZER, D = PTHREAD_COND_INITIALIZER;
static int waiting, tickets, woke, gen, stop;
static struct timespec at(clockid_t c, long ms) { struct timespec t; clock_gettime(c, &t); t.tv_sec += ms / 1000; t.tv_nsec += ms % 1000 * 1000000; if (t.tv_nsec >= 1000000000) { t.tv_sec++; t.tv_nsec -= 1000000000; } return t; }
static long since(struct timespec s) { struct timespec e; clock_gettime(CLOCK_MONOTONIC, &e); return (e.tv_sec - s.tv_sec) * 1000 + (e.tv_nsec - s.tv_nsec) / 1000000; }
static void *signalled(void *a) { pthread_mutex_lock(&M); waiting++; pthread_cond_signal(&D); while (!tickets) pthread_cond_wait(&C, &M); tickets--; woke++; pthread_cond_signal(&D); pthread_mutex_unlock(&M); return 0; }
static void *broad(void *a) { pthread_mutex_lock(&M); for (int g = 0; g < 200; g++) { int my = gen; waiting++; pthread_cond_signal(&D); while (gen == my) pthread_cond_wait(&C, &M); woke++; } pthread_cond_signal(&D); pthread_mutex_unlock(&M); return 0; }
int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0); alarm(25);
  clockid_t clocks[] = { CLOCK_REALTIME, CLOCK_MONOTONIC }; const char *cn[] = { "realtime", "monotonic" };
  for (int k = 0; k < 2; k++) {
    pthread_condattr_t a; pthread_cond_t c; clockid_t got = 99; printf("== %s\n", cn[k]);
    P("attr init", pthread_condattr_init(&a)); P("setclock", pthread_condattr_setclock(&a, clocks[k])); P("getclock", pthread_condattr_getclock(&a, &got)); printf("kept %d\n", got == clocks[k]);
    P("init", pthread_cond_init(&c, &a)); P("attr destroy", pthread_condattr_destroy(&a));
    struct timespec s = at(CLOCK_MONOTONIC, 0), t = at(clocks[k], 150); pthread_mutex_lock(&M);
    int r = 0; while (r == 0) r = pthread_cond_timedwait(&c, &M, &t); long ms = since(s); P("timedwait", r); printf("after at least 140ms %d, under 3s %d\n", ms >= 140, ms < 3000);
    P("still owns the mutex", pthread_mutex_trylock(&M));
    struct timespec past = { 1, 0 }, neg = { -1, 0 }, bad = { 0, 1000000000 };
    P("past", pthread_cond_timedwait(&c, &M, &past)); P("bad nsec", pthread_cond_timedwait(&c, &M, &bad));
    pthread_mutex_unlock(&M); P("signal nobody", pthread_cond_signal(&c)); P("broadcast nobody", pthread_cond_broadcast(&c));
    pthread_mutex_lock(&M); t = at(clocks[k], 50); P("an earlier signal is not kept", pthread_cond_timedwait(&c, &M, &t)); pthread_mutex_unlock(&M);
    P("destroy", pthread_cond_destroy(&c));
  }
  { printf("== attributes\n"); pthread_condattr_t a; pthread_condattr_init(&a); int v = -1; clockid_t got = 99;
    pthread_condattr_getclock(&a, &got); printf("default realtime %d\n", got == CLOCK_REALTIME);
    P("getpshared", pthread_condattr_getpshared(&a, &v)); printf("private %d\n", v == PTHREAD_PROCESS_PRIVATE);
    P("setpshared", pthread_condattr_setpshared(&a, PTHREAD_PROCESS_SHARED)); pthread_condattr_getpshared(&a, &v); printf("shared %d\n", v == PTHREAD_PROCESS_SHARED);
    P("setpshared bad", pthread_condattr_setpshared(&a, 9)); P("setclock cpu time", pthread_condattr_setclock(&a, CLOCK_PROCESS_CPUTIME_ID)); P("setclock bad", pthread_condattr_setclock(&a, 1234)); pthread_condattr_destroy(&a); }
  { printf("== one signal, one wake-up\n"); pthread_t t[64]; waiting = woke = tickets = 0; pthread_mutex_lock(&M);
    for (int i = 0; i < 64; i++) pthread_create(&t[i], 0, signalled, 0);
    while (waiting < 64) pthread_cond_wait(&D, &M);
    for (int i = 0; i < 64; i++) { tickets++; pthread_cond_signal(&C); while (woke <= i) pthread_cond_wait(&D, &M); }
    pthread_mutex_unlock(&M); for (int i = 0; i < 64; i++) pthread_join(t[i], 0); printf("woke %d of 64, tickets left %d\n", woke, tickets); }
  { printf("== signals without waiting for each\n"); pthread_t t[64]; waiting = woke = tickets = 0; pthread_mutex_lock(&M);
    for (int i = 0; i < 64; i++) pthread_create(&t[i], 0, signalled, 0);
    while (waiting < 64) pthread_cond_wait(&D, &M);
    for (int i = 0; i < 64; i++) { tickets++; pthread_cond_signal(&C); }
    while (woke < 64) pthread_cond_wait(&D, &M);
    pthread_mutex_unlock(&M); for (int i = 0; i < 64; i++) pthread_join(t[i], 0); printf("woke %d of 64\n", woke); }
  { printf("== broadcast 200 rounds, 64 threads\n"); pthread_t t[64]; waiting = woke = gen = 0; pthread_mutex_lock(&M);
    for (int i = 0; i < 64; i++) pthread_create(&t[i], 0, broad, 0);
    for (int g = 0; g < 200; g++) { while (waiting < 64 * (g + 1)) pthread_cond_wait(&D, &M); gen++; pthread_cond_broadcast(&C); }
    pthread_mutex_unlock(&M); for (int i = 0; i < 64; i++) pthread_join(t[i], 0); printf("woke %d of %d\n", woke, 64 * 200); }
  return 0;
}
