// A number past the last signal is refused with EINVAL, also where its low byte is a signal or 0.
// covers: f:pthread_kill f:pthread_self
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <unistd.h>

int main(void) {
  int numbers[] = { 0, 65, 256, 4096, 256 + SIGKILL, -1 };
  for (int i = 0; i < 6; i++) {
    errno = 0;
    int r = kill(getpid(), numbers[i]);
    printf("kill %d: %d %d\n", numbers[i], r, errno == EINVAL);
  }
  errno = 0;
  int r = raise(256 + SIGKILL);
  printf("raise %d %d, pthread_kill %d\n", r, errno == EINVAL, pthread_kill(pthread_self(), 256 + SIGKILL) == EINVAL);
  return 0;
}
