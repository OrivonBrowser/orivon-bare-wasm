// A garbage collector stops every thread by a signal and looks at its stack while the handler waits, sem_post(3), pthread_kill(3).
// limit: 120
// covers: f:pthread_kill f:sem_post f:sem_wait f:sigsuspend f:sigfillset f:sigdelset
#include "t.h"
#include <pthread.h>
#include <semaphore.h>
#include <stdatomic.h>
#include <stdint.h>
#define THREADS 4
#ifndef ROUNDS
#define ROUNDS 1000
#endif
#define STOP SIGUSR1
#define GO SIGUSR2

struct node { struct node *next; uint32_t mark, live; };
static sem_t stopped, resumed;
static atomic_int epoch, quit, running;
static _Thread_local int me;
static struct { char *low, *high; pthread_t id; } at[THREADS];
static atomic_long work[THREADS];
static pthread_mutex_t heap = PTHREAD_MUTEX_INITIALIZER;
static int bad;

static void go(int s) {}
static void stop(int s) {
  int e = errno, seen = atomic_load(&epoch);
  volatile char here = 0;
  at[me].low = (char *)&here;
  sem_post(&stopped);
  sigset_t wait;
  sigfillset(&wait); sigdelset(&wait, GO);
  do sigsuspend(&wait); while (atomic_load(&epoch) == seen);
  sem_post(&resumed);
  errno = e;
}
static void *mutator(void *a) {
  volatile uintptr_t root[8];
  me = (int)(intptr_t)a;
  at[me].high = (char *)&root[8];
  for (int i = 0; i < 8; i++) root[i] = 0xabc00000u + me * 256 + i;
  atomic_fetch_add(&running, 1);
  unsigned n = 0;
  while (!atomic_load(&quit)) {
    n++;
    atomic_fetch_add(&work[me], 1);
    switch (me % 4) {
      case 0: break;                                              /* computes */
      case 1: { void *q = malloc(100 + n % 1000); free(q); break; } /* in malloc's lock */
      case 2: pthread_mutex_lock(&heap); pthread_mutex_unlock(&heap); break;
      case 3: { struct timespec t = {0, 100000}; nanosleep(&t, 0); break; }
    }
    for (int i = 0; i < 8; i++) if (root[i] != 0xabc00000u + me * 256 + i) bad++;
  }
  return 0;
}

int main(void) {
  sem_init(&stopped, 0, 0); sem_init(&resumed, 0, 0);
  struct sigaction sa;
  memset(&sa, 0, sizeof sa);
  sa.sa_flags = SA_RESTART; sigfillset(&sa.sa_mask);
  sa.sa_handler = stop; sigaction(STOP, &sa, 0);
  sa.sa_handler = go; sigaction(GO, &sa, 0);
  every(ITIMER_REAL, 0, 0);
  for (int i = 0; i < THREADS; i++) pthread_create(&at[i].id, 0, mutator, (void *)(intptr_t)i);
  while (atomic_load(&running) < THREADS) usleep(100);
  int moved = 0, found = 0;
  for (int r = 0; r < ROUNDS; r++) {
    for (int i = 0; i < THREADS; i++) pthread_kill(at[i].id, STOP);
    for (int i = 0; i < THREADS; i++) while (sem_wait(&stopped)) ;
    long before[THREADS];
    for (int i = 0; i < THREADS; i++) before[i] = atomic_load(&work[i]);
    if (r % 50 == 0) usleep(300);
    for (int i = 0; i < THREADS; i++) {
      if (before[i] != atomic_load(&work[i])) moved++;
      int roots = 0;
      for (uintptr_t *w = (uintptr_t *)((uintptr_t)at[i].low & ~(sizeof(uintptr_t) - 1)); (char *)w < at[i].high; w++) if (*w >= 0xabc00000u + i * 256 && *w < 0xabc00000u + i * 256 + 8) roots++;
      if (roots >= 8) found++;
    }
    atomic_fetch_add(&epoch, 1);
    for (int i = 0; i < THREADS; i++) pthread_kill(at[i].id, GO);
    for (int i = 0; i < THREADS; i++) while (sem_wait(&resumed)) ;
  }
  atomic_store(&quit, 1);
  for (int i = 0; i < THREADS; i++) pthread_join(at[i].id, 0);
  int each = 0;
  for (int i = 0; i < THREADS; i++) each += work[i] > ROUNDS / 100;
  SAY("%d rounds: moved while stopped %d, roots found in %d of %d, spoilt %d, all worked %d", ROUNDS, moved, found, ROUNDS * THREADS, bad, each == THREADS);
  return 0;
}
