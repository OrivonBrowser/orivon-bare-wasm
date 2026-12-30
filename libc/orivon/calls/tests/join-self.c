// A thread that joins itself is told EDEADLK, as glibc tells it, and is joined by another afterwards.
// build: eh
// covers: f:pthread_join f:pthread_self
#include <errno.h>
#include <pthread.h>
#include <stdio.h>

static void *joins_itself(void *unused) {
  (void)unused;
  printf("self in thread %d\n", pthread_join(pthread_self(), NULL) == EDEADLK);
  return (void *)7;
}

int main(void) {
  pthread_t thread;
  void *result = 0;
  pthread_create(&thread, 0, joins_itself, 0);
  printf("join %d\n", pthread_join(thread, &result));
  printf("result %ld\n", (long)result);
  printf("self in main %d\n", pthread_join(pthread_self(), NULL) == EDEADLK);
  return 0;
}
