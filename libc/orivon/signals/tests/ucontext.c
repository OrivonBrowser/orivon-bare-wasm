// A handler with SA_SIGINFO is given a context, and what it puts in uc_sigmask is the mask after it returns, as on Linux.
// covers: f:sigismember
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <ucontext.h>

static void handler(int sig, siginfo_t *info, void *context) {
  ucontext_t *uc = context;
  printf("context %d\n", uc != 0);
  if (!uc) return;
  printf("its own signal in the mask to go back to %d\n", sigismember(&uc->uc_sigmask, SIGUSR1));
  printf("a blocked one in it %d\n", sigismember(&uc->uc_sigmask, SIGUSR2));
  sigaddset(&uc->uc_sigmask, SIGWINCH);
}

int main(void) {
  struct sigaction action;
  memset(&action, 0, sizeof action);
  action.sa_sigaction = handler;
  action.sa_flags = SA_SIGINFO;
  sigaction(SIGUSR1, &action, 0);
  sigset_t set, now;
  sigemptyset(&set);
  sigaddset(&set, SIGUSR2);
  sigprocmask(SIG_BLOCK, &set, 0);
  raise(SIGUSR1);
  sigprocmask(SIG_BLOCK, 0, &now);
  printf("after: added %d, blocked before %d, own %d\n", sigismember(&now, SIGWINCH), sigismember(&now, SIGUSR2), sigismember(&now, SIGUSR1));
  return 0;
}
