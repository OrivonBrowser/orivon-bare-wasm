// build: fork
// A timed wait whose deadline is now, or all but now, times out: it does not become a wait without an end.
// covers: f:pthread_cond_timedwait f:sem_timedwait
#include <errno.h>
#include <pthread.h>
#include <semaphore.h>
#include "watch.h"

static int body(long rounds) {
  sem_t sem;
  pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
  pthread_cond_t cond = PTHREAD_COND_INITIALIZER;
  sem_init(&sem, 0, 0);
  pthread_mutex_lock(&lock);
  long wrong = 0;
  for (long i = 0; i < rounds; i++) {
    struct timespec at;
    clock_gettime(CLOCK_REALTIME, &at);
    at.tv_nsec += (long)(i % 397 * 244.140625);  // steps of the clock from now, so that some have exactly nothing left
    if (at.tv_nsec >= 1000000000) { at.tv_nsec -= 1000000000; at.tv_sec++; }
    if (sem_timedwait(&sem, &at) != -1 || errno != ETIMEDOUT) wrong++;
    clock_gettime(CLOCK_REALTIME, &at);
    if (pthread_cond_timedwait(&cond, &lock, &at) != ETIMEDOUT) wrong++;
    (*progress)++;
  }
  printf("deadlines that did not time out: %ld\n", wrong);
  return 0;
}

int main(int argc, char **argv) { return watched("deadline", body, rounds_of(argc, argv, 20000)); }
