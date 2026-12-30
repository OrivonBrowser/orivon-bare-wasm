// A signal the running handler's mask holds back, and nothing handles, waits for the handler to end.
// build: fork
// covers: f:fork f:sigismember
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

static void handler (int s)
{
  raise (SIGUSR1);
  sigset_t pending;
  sigpending (&pending);
  printf ("in the handler, pending %d\n", sigismember (&pending, SIGUSR1));
  fflush (stdout);
}

int main (void)
{
  int r = sigpause (-1);
  printf ("sigpause out of range %d %d\n", r, errno == EINVAL);
  fflush (stdout);
  if (!fork ()) {
    struct sigaction act = { .sa_handler = handler };
    sigaddset (&act.sa_mask, SIGUSR1);
    sigaction (SIGTTOU, &act, NULL);
    raise (SIGTTOU);
    _exit (0);
  }
  int status;
  wait (&status);
  printf ("then ended by it %d\n", WIFSIGNALED (status) && WTERMSIG (status) == SIGUSR1);
  return 0;
}
