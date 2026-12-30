// A process-shared mutex can be destroyed, and default thread attributes answer for their stack with none.
// covers: f:pthread_mutex_destroy
#include <pthread.h>
#include <stdio.h>

int main(void) {
  pthread_mutexattr_t shared;
  pthread_mutexattr_init(&shared);
  pthread_mutexattr_setpshared(&shared, PTHREAD_PROCESS_SHARED);
  pthread_mutex_t mutex;
  int made = pthread_mutex_init(&mutex, &shared);
  pthread_mutex_lock(&mutex);
  pthread_mutex_unlock(&mutex);
  printf("shared mutex %d %d\n", made, pthread_mutex_destroy(&mutex));

  pthread_attr_t attr;
  pthread_attr_init(&attr);
  void *address;
  size_t size = 0;
  int result = pthread_attr_getstack(&attr, &address, &size);
  printf("default stack %d %d\n", result, size == 0);
  return 0;
}
