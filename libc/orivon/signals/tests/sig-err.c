// signal() answers SIG_ERR, which is -1 as on Linux, so a program that compares with the number finds it too.
#include <errno.h>
#include <signal.h>
#include <stdio.h>

static void handler(int sig) { (void)sig; }

int main(void) {
  errno = 0;
  void (*old)(int) = signal(SIGKILL, handler);
  printf("SIGKILL: SIG_ERR %d, -1 %d, EINVAL %d\n", old == SIG_ERR, (long)old == -1, errno == EINVAL);
  errno = 0;
  old = signal(1000, handler);
  printf("no such signal: SIG_ERR %d, -1 %d, EINVAL %d\n", old == SIG_ERR, old == (void (*)(int))-1, errno == EINVAL);
  old = signal(SIGUSR1, handler);
  printf("a first handler: SIG_DFL %d\n", old == SIG_DFL);
  old = signal(SIGUSR1, SIG_IGN);
  printf("then: the handler %d\n", old == handler);
  old = signal(SIGUSR1, SIG_DFL);
  printf("then: SIG_IGN %d, not SIG_ERR %d\n", old == SIG_IGN, old != SIG_ERR);
  return 0;
}
