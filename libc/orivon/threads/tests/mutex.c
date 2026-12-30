// Every kind of mutex, and what misuse of each returns.
// covers: f:pthread_mutex_init f:pthread_mutex_destroy f:pthread_mutex_lock f:pthread_mutex_unlock f:pthread_mutex_trylock f:pthread_mutex_timedlock
// covers: f:pthread_mutexattr_init f:pthread_mutexattr_destroy f:pthread_mutexattr_settype f:pthread_mutexattr_gettype f:pthread_mutexattr_setpshared
// covers: f:pthread_mutexattr_getpshared f:pthread_mutexattr_getrobust f:pthread_mutexattr_getprotocol f:pthread_mutex_consistent b:40
#include <pthread.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <limits.h>
static const char *E(int e) { switch (e) { case 0: return "0"; case EINVAL: return "EINVAL"; case EBUSY: return "EBUSY"; case EPERM: return "EPERM";
  case EDEADLK: return "EDEADLK"; case ETIMEDOUT: return "ETIMEDOUT"; case EAGAIN: return "EAGAIN"; case EOWNERDEAD: return "EOWNERDEAD";
  case ENOTRECOVERABLE: return "ENOTRECOVERABLE"; case ENOTSUP: return "ENOTSUP"; } static char b[16]; sprintf(b, "errno%d", e); return b; }
#define P(l, x) printf(l " %s\n", E(x))
static struct timespec after(long ms) { struct timespec t; clock_gettime(CLOCK_REALTIME, &t); t.tv_sec += ms / 1000; t.tv_nsec += ms % 1000 * 1000000; if (t.tv_nsec >= 1000000000) { t.tv_sec++; t.tv_nsec -= 1000000000; } return t; }
static pthread_mutex_t M;
static void *other_try(void *a) { return (void *)(long)pthread_mutex_trylock(&M); }
static void *other_unlock(void *a) { return (void *)(long)pthread_mutex_unlock(&M); }
static void *other_timed(void *a) { struct timespec t = after(50); int r = pthread_mutex_timedlock(&M, &t); if (!r) pthread_mutex_unlock(&M); return (void *)(long)r; }
static int in(void *(*f)(void *)) { pthread_t t; void *r; pthread_create(&t, 0, f, 0); pthread_join(t, &r); return (int)(long)r; }
static long count; static int inside, overlap;
static void *adder(void *a) { for (int i = 0; i < 20000; i++) { pthread_mutex_lock(&M); if (inside++) overlap = 1; count++; inside--; pthread_mutex_unlock(&M); } return 0; }
static void hammer(const char *what) { pthread_t t[8]; count = 0; for (int i = 0; i < 8; i++) pthread_create(&t[i], 0, adder, 0); for (int i = 0; i < 8; i++) pthread_join(t[i], 0); printf("%s count %ld overlap %d\n", what, count, overlap); }
static void *die_holding(void *a) { pthread_mutex_lock(&M); return 0; }
int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0); alarm(20);
  static pthread_mutex_t stat = PTHREAD_MUTEX_INITIALIZER;
  P("static lock", pthread_mutex_lock(&stat)); P("static trylock held", pthread_mutex_trylock(&stat)); P("static unlock", pthread_mutex_unlock(&stat));
  int kinds[] = { PTHREAD_MUTEX_NORMAL, PTHREAD_MUTEX_ERRORCHECK, PTHREAD_MUTEX_RECURSIVE, PTHREAD_MUTEX_DEFAULT };
  const char *names[] = { "normal", "errorcheck", "recursive", "default" };
  for (int k = 0; k < 4; k++) {
    pthread_mutexattr_t a; int got = -1; printf("== %s\n", names[k]);
    P("attr init", pthread_mutexattr_init(&a)); P("settype", pthread_mutexattr_settype(&a, kinds[k])); P("gettype", pthread_mutexattr_gettype(&a, &got)); printf("type kept %d\n", got == kinds[k]);
    P("init", pthread_mutex_init(&M, &a)); P("attr destroy", pthread_mutexattr_destroy(&a));
    P("lock", pthread_mutex_lock(&M));
    P("other trylock", in(other_try)); P("other timedlock", in(other_timed));
    if (kinds[k] != PTHREAD_MUTEX_NORMAL && kinds[k] != PTHREAD_MUTEX_DEFAULT) {
      P("other unlock", in(other_unlock));
      P("relock", pthread_mutex_lock(&M));
      if (kinds[k] == PTHREAD_MUTEX_RECURSIVE) { P("retry", pthread_mutex_trylock(&M)); struct timespec t = after(10); P("retimed", pthread_mutex_timedlock(&M, &t));
        P("u1", pthread_mutex_unlock(&M)); P("u2", pthread_mutex_unlock(&M)); P("u3", pthread_mutex_unlock(&M)); P("other while once held", in(other_try)); }
      else { P("retry", pthread_mutex_trylock(&M)); struct timespec t = after(10); P("retimed", pthread_mutex_timedlock(&M, &t)); }
    } else { struct timespec t = after(30); P("self timedlock", pthread_mutex_timedlock(&M, &t)); P("self trylock", pthread_mutex_trylock(&M)); }
    P("unlock", pthread_mutex_unlock(&M));
    if (kinds[k] == PTHREAD_MUTEX_ERRORCHECK || kinds[k] == PTHREAD_MUTEX_RECURSIVE) P("unlock unheld", pthread_mutex_unlock(&M));
    struct timespec bad = { 0, 1000000000 }, past = { 1, 0 };
    P("free with bad time", pthread_mutex_timedlock(&M, &bad)); pthread_mutex_unlock(&M);
    P("free with past time", pthread_mutex_timedlock(&M, &past));
    P("held, other bad time trylock", in(other_try)); pthread_mutex_unlock(&M);
    P("consistent not robust", pthread_mutex_consistent(&M));
    hammer(names[k]);
    P("destroy", pthread_mutex_destroy(&M));
  }
  { printf("== timedlock errors\n"); pthread_mutex_init(&M, 0); pthread_mutex_lock(&M); struct timespec bad = { 0, -1 }, past = { 1, 0 };
    P("held past", pthread_mutex_timedlock(&M, &past)); P("held bad nsec", pthread_mutex_timedlock(&M, &bad));
    struct timespec s = after(0), e; clock_gettime(CLOCK_MONOTONIC, &s); struct timespec t = after(120); P("held 120ms", pthread_mutex_timedlock(&M, &t)); clock_gettime(CLOCK_MONOTONIC, &e);
    long ms = (e.tv_sec - s.tv_sec) * 1000 + (e.tv_nsec - s.tv_nsec) / 1000000; printf("waited long enough %d, not for ever %d\n", ms >= 100, ms < 3000); pthread_mutex_unlock(&M); pthread_mutex_destroy(&M); }
  { printf("== attributes\n"); pthread_mutexattr_t a; pthread_mutexattr_init(&a); int v = -1;
    P("gettype", pthread_mutexattr_gettype(&a, &v)); printf("default type is DEFAULT %d\n", v == PTHREAD_MUTEX_DEFAULT);
    P("getpshared", pthread_mutexattr_getpshared(&a, &v)); printf("private %d\n", v == PTHREAD_PROCESS_PRIVATE);
    P("setpshared shared", pthread_mutexattr_setpshared(&a, PTHREAD_PROCESS_SHARED)); pthread_mutexattr_getpshared(&a, &v); printf("shared %d\n", v == PTHREAD_PROCESS_SHARED);
    P("setpshared bad", pthread_mutexattr_setpshared(&a, 7)); P("settype bad", pthread_mutexattr_settype(&a, 99));
    P("getrobust", pthread_mutexattr_getrobust(&a, &v)); printf("stalled %d\n", v == PTHREAD_MUTEX_STALLED);
    P("getprotocol", pthread_mutexattr_getprotocol(&a, &v)); printf("none %d\n", v == PTHREAD_PRIO_NONE);
    pthread_mutex_init(&M, &a); hammer("process shared"); pthread_mutex_destroy(&M); pthread_mutexattr_destroy(&a); }
  return 0;
}
