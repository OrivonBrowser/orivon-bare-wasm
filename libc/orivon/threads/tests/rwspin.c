// Read-write locks, spin locks and barriers.
// covers: f:pthread_rwlock_init f:pthread_rwlock_destroy f:pthread_rwlock_rdlock f:pthread_rwlock_wrlock f:pthread_rwlock_unlock f:pthread_rwlock_tryrdlock f:pthread_rwlock_trywrlock
// covers: f:pthread_rwlock_timedrdlock f:pthread_rwlock_timedwrlock f:pthread_rwlockattr_init f:pthread_rwlockattr_destroy f:pthread_rwlockattr_getpshared f:pthread_rwlockattr_setpshared
// covers: f:pthread_spin_init f:pthread_spin_destroy f:pthread_spin_lock f:pthread_spin_trylock f:pthread_spin_unlock
// covers: f:pthread_barrier_init f:pthread_barrier_destroy f:pthread_barrier_wait f:pthread_barrierattr_init f:pthread_barrierattr_destroy f:pthread_barrierattr_getpshared f:pthread_barrierattr_setpshared
#include <pthread.h>
#include <errno.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
static const char *E(int e) { switch (e) { case 0: return "0"; case EINVAL: return "EINVAL"; case EBUSY: return "EBUSY"; case EPERM: return "EPERM"; case ETIMEDOUT: return "ETIMEDOUT"; case EDEADLK: return "EDEADLK"; } static char b[16]; sprintf(b, "errno%d", e); return b; }
#define P(l, x) printf(l " %s\n", E(x))
static struct timespec after(long ms) { struct timespec t; clock_gettime(CLOCK_REALTIME, &t); t.tv_sec += ms / 1000; t.tv_nsec += ms % 1000 * 1000000; if (t.tv_nsec >= 1000000000) { t.tv_sec++; t.tv_nsec -= 1000000000; } return t; }
static pthread_rwlock_t L; static pthread_spinlock_t S; static pthread_barrier_t B;
static void *tr(void *a) { int r = pthread_rwlock_tryrdlock(&L); if (!r) pthread_rwlock_unlock(&L); return (void *)(long)r; }
static void *tw(void *a) { int r = pthread_rwlock_trywrlock(&L); if (!r) pthread_rwlock_unlock(&L); return (void *)(long)r; }
static void *dr(void *a) { struct timespec t = after(40); int r = pthread_rwlock_timedrdlock(&L, &t); if (!r) pthread_rwlock_unlock(&L); return (void *)(long)r; }
static void *dw(void *a) { struct timespec t = after(40); int r = pthread_rwlock_timedwrlock(&L, &t); if (!r) pthread_rwlock_unlock(&L); return (void *)(long)r; }
static int in(void *(*f)(void *)) { pthread_t t; void *r; pthread_create(&t, 0, f, 0); pthread_join(t, &r); return (int)(long)r; }
static int a, b, torn, readers, peak;
static void *reader(void *x) { for (int i = 0; i < 4000; i++) { pthread_rwlock_rdlock(&L); if (a != b) torn++; pthread_rwlock_unlock(&L); } return 0; }
static void *writer(void *x) { for (int i = 0; i < 4000; i++) { pthread_rwlock_wrlock(&L); a++; b++; pthread_rwlock_unlock(&L); } return 0; }
static void *together(void *x) { pthread_rwlock_rdlock(&L); pthread_barrier_wait(&B); pthread_rwlock_unlock(&L); return 0; }
static volatile long sc; static int sin_, sover;
static void *spinner(void *x) { for (int i = 0; i < 20000; i++) { pthread_spin_lock(&S); if (sin_++) sover = 1; sc++; sin_--; pthread_spin_unlock(&S); } return 0; }
static void *stry(void *x) { return (void *)(long)pthread_spin_trylock(&S); }
static int arrived[50], serial[50], early;
static void *rounds(void *x) { for (int g = 0; g < 50; g++) { __atomic_add_fetch(&arrived[g], 1, 5); int r = pthread_barrier_wait(&B); if (r == PTHREAD_BARRIER_SERIAL_THREAD) __atomic_add_fetch(&serial[g], 1, 5); else if (r) early++; if (arrived[g] != 16) early++; } return 0; }
int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0); alarm(30); pthread_t t[16];
  P("rw init", pthread_rwlock_init(&L, 0)); P("rdlock", pthread_rwlock_rdlock(&L)); P("rdlock again", pthread_rwlock_rdlock(&L)); P("other tryrd", in(tr)); P("other trywr", in(tw)); P("other timedwr", in(dw)); P("other timedrd", in(dr));
  P("unlock", pthread_rwlock_unlock(&L)); P("trywr with one reader left", in(tw)); P("unlock", pthread_rwlock_unlock(&L)); P("trywr free", pthread_rwlock_trywrlock(&L)); P("other tryrd", in(tr)); P("other trywr", in(tw)); P("other timedrd", in(dr)); P("unlock", pthread_rwlock_unlock(&L));
  P("wrlock", pthread_rwlock_wrlock(&L)); P("unlock", pthread_rwlock_unlock(&L));
  { struct timespec bad = { 0, 1000000000 }, past = { 1, 0 }; P("free past rd", pthread_rwlock_timedrdlock(&L, &past)); pthread_rwlock_unlock(&L); P("free past wr", pthread_rwlock_timedwrlock(&L, &past)); P("held past wr", pthread_rwlock_timedwrlock(&L, &past) == 0); pthread_rwlock_unlock(&L); }
  for (int i = 0; i < 4; i++) pthread_create(&t[i], 0, reader, 0); for (int i = 4; i < 8; i++) pthread_create(&t[i], 0, writer, 0); for (int i = 0; i < 8; i++) pthread_join(t[i], 0); printf("writes %d %d torn %d\n", a, b, torn);
  pthread_barrier_init(&B, 0, 9); for (int i = 0; i < 8; i++) pthread_create(&t[i], 0, together, 0); pthread_barrier_wait(&B); for (int i = 0; i < 8; i++) pthread_join(t[i], 0); puts("8 readers held it together"); pthread_barrier_destroy(&B);
  P("rw destroy", pthread_rwlock_destroy(&L));
  { pthread_rwlockattr_t at; int v = -1; P("attr init", pthread_rwlockattr_init(&at)); P("getpshared", pthread_rwlockattr_getpshared(&at, &v)); printf("private %d\n", v == 0); P("setpshared", pthread_rwlockattr_setpshared(&at, 1)); pthread_rwlockattr_getpshared(&at, &v); printf("shared %d\n", v == 1); P("setpshared bad", pthread_rwlockattr_setpshared(&at, 7)); P("init shared", pthread_rwlock_init(&L, &at)); P("lock", pthread_rwlock_wrlock(&L)); P("un", pthread_rwlock_unlock(&L)); P("destroy", pthread_rwlockattr_destroy(&at)); }
  { static pthread_rwlock_t s = PTHREAD_RWLOCK_INITIALIZER; P("static rd", pthread_rwlock_rdlock(&s)); P("static un", pthread_rwlock_unlock(&s)); P("static wr", pthread_rwlock_wrlock(&s)); P("static un", pthread_rwlock_unlock(&s)); }
  P("spin init", pthread_spin_init(&S, PTHREAD_PROCESS_PRIVATE)); P("spin lock", pthread_spin_lock(&S)); P("spin trylock held", in(stry)); P("unlock", pthread_spin_unlock(&S)); P("trylock free", pthread_spin_trylock(&S)); P("unlock", pthread_spin_unlock(&S));
  for (int i = 0; i < 8; i++) pthread_create(&t[i], 0, spinner, 0); for (int i = 0; i < 8; i++) pthread_join(t[i], 0); printf("spin count %ld overlap %d\n", sc, sover); P("spin destroy", pthread_spin_destroy(&S)); P("shared spin", pthread_spin_init(&S, PTHREAD_PROCESS_SHARED)); P("lock", pthread_spin_lock(&S)); P("unlock", pthread_spin_unlock(&S)); pthread_spin_destroy(&S);
  P("barrier count 0", pthread_barrier_init(&B, 0, 0)); P("barrier of 1", pthread_barrier_init(&B, 0, 1)); printf("alone is serial %d %d\n", pthread_barrier_wait(&B) == PTHREAD_BARRIER_SERIAL_THREAD, pthread_barrier_wait(&B) == PTHREAD_BARRIER_SERIAL_THREAD); P("destroy", pthread_barrier_destroy(&B));
  P("barrier 16", pthread_barrier_init(&B, 0, 16)); for (int i = 0; i < 16; i++) pthread_create(&t[i], 0, rounds, 0); for (int i = 0; i < 16; i++) pthread_join(t[i], 0);
  int ok = 0; for (int g = 0; g < 50; g++) ok += serial[g] == 1; printf("rounds with one serial thread %d, wrong %d\n", ok, early); P("destroy", pthread_barrier_destroy(&B));
  { pthread_barrierattr_t at; int v = -1; P("attr init", pthread_barrierattr_init(&at)); P("getpshared", pthread_barrierattr_getpshared(&at, &v)); printf("private %d\n", v == 0); P("setpshared", pthread_barrierattr_setpshared(&at, 1)); pthread_barrierattr_getpshared(&at, &v); printf("shared %d\n", v == 1); P("setpshared bad", pthread_barrierattr_setpshared(&at, 7)); P("shared barrier", pthread_barrier_init(&B, &at, 1)); printf("wait serial %d\n", pthread_barrier_wait(&B) == PTHREAD_BARRIER_SERIAL_THREAD); pthread_barrier_destroy(&B); P("destroy", pthread_barrierattr_destroy(&at)); }
  return 0;
}
