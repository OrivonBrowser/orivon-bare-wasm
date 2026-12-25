// RLIMIT_SIGPENDING bounds the queued real-time signals: past it a send that carries information answers EAGAIN.
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>

int main(void) {
  sigset_t set;
  sigemptyset(&set);
  sigaddset(&set, SIGRTMIN);
  sigaddset(&set, SIGUSR1);
  pthread_sigmask(SIG_BLOCK, &set, 0);
  struct rlimit limit;
  getrlimit(RLIMIT_SIGPENDING, &limit);
  limit.rlim_cur = 0;
  setrlimit(RLIMIT_SIGPENDING, &limit);
  union sigval value = {.sival_int = 7};
  errno = 0;
  int r = syscall(SYS_tgkill, getpid(), syscall(SYS_gettid), SIGRTMIN);
  printf("tgkill at 0: %d EAGAIN %d\n", r, errno == EAGAIN);
  errno = 0;
  r = sigqueue(getpid(), SIGRTMIN, value);
  printf("sigqueue at 0: %d EAGAIN %d\n", r, errno == EAGAIN);
  r = kill(getpid(), SIGUSR1);
  printf("kill of a standard signal at 0: %d\n", r);
  return 0;
}
