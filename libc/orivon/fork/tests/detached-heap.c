// build: eh
// limit: 120
// Threads that end while others allocate: a block of an ended thread's stack goes to whoever asks next, and nothing may
// write into it any more. One thread fills blocks of those sizes and checks them; detached and joined threads come and go.
// covers: f:pthread_create
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define THREADS 1000
#define CHECKERS 3

static _Atomic int ended, stop, wrong;

static void *brief(void *arg) {
  // Ends with a waiter in malloc more often than not: the block is freed while the checkers ask for one.
  atomic_fetch_add(&ended, 1);
  return arg;
}

static void *check(void *arg) {
  static const size_t sizes[] = {65536, 69632, 73728, 77824, 81920, 90112, 98304, 131072, 135168, 139264, 147456};
  unsigned char fill = 0x40 + (long)arg;
  for (unsigned n = 0; !stop; n++) {
    size_t size = sizes[(n + (long)arg) % (sizeof sizes / sizeof *sizes)] + 16 * (n % 64);
    unsigned char *p = malloc(size);
    if (!p) continue;
    memset(p, fill, size);
    sched_yield();
    for (size_t i = 0; i < size; i++)
      if (p[i] != fill) { atomic_fetch_add(&wrong, 1); break; }
    free(p);
  }
  return 0;
}

static void run(int detached) {
  pthread_t checkers[CHECKERS], t;
  pthread_attr_t attr;
  pthread_attr_init(&attr);
  pthread_attr_setstacksize(&attr, 65536);
  if (detached) pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
  ended = stop = wrong = 0;
  for (long i = 0; i < CHECKERS; i++) pthread_create(&checkers[i], 0, check, (void *)i);
  for (int i = 0; i < THREADS; i++) {
    if (pthread_create(&t, &attr, brief, 0)) { printf("no thread\n"); break; }
    if (!detached) pthread_join(t, 0);
    else while (i - ended > 6) sched_yield();
  }
  while (ended < THREADS) sched_yield();
  stop = 1;
  for (int i = 0; i < CHECKERS; i++) pthread_join(checkers[i], 0);
  printf("%s: %s\n", detached ? "detached" : "joined", wrong ? "a block was written into" : "no block was written into");
}

int main(void) {
  run(1);
  run(0);
  return 0;
}
