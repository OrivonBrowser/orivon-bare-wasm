// A handler installed with SA_RESETHAND runs once: afterwards the action is the default one, and the flags are kept.
#include <signal.h>
#include <stdio.h>
#include <string.h>

static volatile int ran;
static void caught(int signal, siginfo_t *info, void *context) { ran++; }

int main(void) {
  struct sigaction sa, after;
  memset(&sa, 0, sizeof sa);
  sa.sa_sigaction = caught;
  sa.sa_flags = SA_SIGINFO | SA_RESETHAND;
  sigaction(SIGUSR1, &sa, 0);
  raise(SIGUSR1);
  sigaction(SIGUSR1, 0, &after);
  printf("ran %d, default %d, SA_SIGINFO kept %d\n", ran, after.sa_handler == SIG_DFL, (after.sa_flags & SA_SIGINFO) != 0);
  return 0;
}
