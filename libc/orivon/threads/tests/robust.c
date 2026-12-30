// A robust mutex whose owner ends while holding it, and a priority-inheritance request beside it.
// covers: f:pthread_mutex_consistent f:pthread_mutexattr_setrobust f:pthread_mutexattr_getrobust b:38
#include <pthread.h>
#include <errno.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
static pthread_mutex_t M;
static void *die(void *a) { pthread_mutex_lock(&M); return 0; }
static const char *E(int e) { return e == 0 ? "0" : e == EOWNERDEAD ? "EOWNERDEAD" : e == ENOTRECOVERABLE ? "ENOTRECOVERABLE" : e == EINVAL ? "EINVAL" : e == EBUSY ? "EBUSY" : e == ETIMEDOUT ? "ETIMEDOUT" : "other"; }
static void end_holding(void) { pthread_t t; pthread_create(&t, 0, die, 0); pthread_join(t, 0); }
int main(void) {
  alarm(20); setvbuf(stdout, 0, _IOLBF, 0); pthread_mutexattr_t a; pthread_mutexattr_init(&a); int v = -9;
  printf("setrobust %d\n", pthread_mutexattr_setrobust(&a, PTHREAD_MUTEX_ROBUST));
  printf("getrobust %d ", pthread_mutexattr_getrobust(&a, &v)); printf("robust %d\n", v == PTHREAD_MUTEX_ROBUST);
  printf("setrobust bad %s\n", E(pthread_mutexattr_setrobust(&a, 9)));
  printf("init %d\n", pthread_mutex_init(&M, &a));
  end_holding(); printf("lock %s\n", E(pthread_mutex_lock(&M))); printf("consistent %s\n", E(pthread_mutex_consistent(&M))); printf("unlock %s\n", E(pthread_mutex_unlock(&M))); printf("lock again %s\n", E(pthread_mutex_lock(&M))); pthread_mutex_unlock(&M);
  printf("consistent not owner dead %s\n", E(pthread_mutex_consistent(&M)));
  end_holding(); printf("trylock %s\n", E(pthread_mutex_trylock(&M))); printf("unlock without consistent %s\n", E(pthread_mutex_unlock(&M))); printf("lock %s\n", E(pthread_mutex_lock(&M))); printf("trylock %s\n", E(pthread_mutex_trylock(&M))); printf("destroy %s\n", E(pthread_mutex_destroy(&M)));
  return 0;
}
