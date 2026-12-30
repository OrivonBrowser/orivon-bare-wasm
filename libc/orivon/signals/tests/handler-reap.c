// build: fork
// A SIGCHLD handler that blocks SIGCHLD while it reaps, as a shell's does, hears of every child after it.
// covers: f:fork
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

static volatile sig_atomic_t reaped;

static void reap (int s)
{
  (void)s;
  int saved = errno;
  sigset_t child, old;
  sigemptyset (&child);
  sigaddset (&child, SIGCHLD);
  sigprocmask (SIG_BLOCK, &child, &old);
  while (waitpid (-1, 0, WNOHANG) > 0) reaped++;
  sigprocmask (SIG_SETMASK, &old, 0);
  errno = saved;
}

static void install (int sig, void (*handler)(int), int flags)
{
  struct sigaction act;
  memset (&act, 0, sizeof act);
  act.sa_handler = handler;
  act.sa_flags = flags;
  sigaction (sig, &act, 0);
}

int main (void)
{
  setvbuf (stdout, 0, _IOLBF, 0);
  // One child after another, each awaited with sigsuspend as a shell does.
  install (SIGCHLD, reap, SA_RESTART);
  sigset_t child, old;
  sigemptyset (&child);
  sigaddset (&child, SIGCHLD);
  alarm (10);
  for (int i = 0; i < 4; i++) {
    sigprocmask (SIG_BLOCK, &child, &old);
    int before = reaped;
    if (!fork ()) _exit (0);
    while (reaped == before) sigsuspend (&old);
    sigprocmask (SIG_SETMASK, &old, 0);
  }
  printf ("reaped %d\n", (int)reaped);

  // The same without ever blocking: pause until the handler has run.
  for (int i = 0; i < 3; i++) {
    int before = reaped;
    pid_t pid = fork ();
    if (!pid) { usleep (30000); _exit (0); }
    while (reaped == before) pause ();
  }
  printf ("reaped %d\n", (int)reaped);

  return 0;
}
