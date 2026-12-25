// A thread cancelled while it waits on a condition, or just before it does, is cancelled and runs its cleanup.
#include <pthread.h>
#include <stdio.h>
#include <time.h>

static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cond = PTHREAD_COND_INITIALIZER;
static int waiting, cleaned;

static void leave(void *arg) {
  waiting = 0;
  cleaned++;
  pthread_cond_signal(&cond);
  pthread_mutex_unlock(&mutex);
}

static void *waiter(void *arg) {
  pthread_mutex_lock(&mutex);
  waiting = 1;
  pthread_cond_signal(&cond);
  pthread_cleanup_push(leave, 0);
  while (waiting) pthread_cond_wait(&cond, &mutex);
  pthread_cleanup_pop(1);
  return 0;
}

int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  for (int round = 0; round < 20; round++) {
    pthread_t thread;
    void *result;
    struct timespec until;
    cleaned = 0;
    pthread_mutex_lock(&mutex);
    pthread_create(&thread, 0, waiter, 0);
    while (!waiting) pthread_cond_wait(&cond, &mutex);
    pthread_cancel(thread);
    clock_gettime(CLOCK_REALTIME, &until);
    until.tv_sec += 2;
    while (waiting && !pthread_cond_timedwait(&cond, &mutex, &until)) {}
    int stuck = waiting;
    waiting = 0;
    pthread_cond_signal(&cond);
    pthread_mutex_unlock(&mutex);
    pthread_join(thread, &result);
    if (stuck || result != PTHREAD_CANCELED || cleaned != 1) {
      printf("round %d: stuck %d, cancelled %d, cleanups %d\n", round, stuck, result == PTHREAD_CANCELED, cleaned);
      return 1;
    }
  }
  printf("20 of 20 cancelled, each with its cleanup\n");
  return 0;
}
