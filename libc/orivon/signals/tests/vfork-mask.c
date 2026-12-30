// build: fork
// What a vfork child sets of its mask is the child's alone: the parent keeps its own, and its pending signals.
// covers: f:read f:sigprocmask f:vfork
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/signalfd.h>
#include <sys/wait.h>

static volatile sig_atomic_t caught;
static void count (int s) { (void)s; caught++; }

static void block (int how, int sig)
{
  sigset_t set;
  sigemptyset (&set);
  sigaddset (&set, sig);
  sigprocmask (how, &set, 0);
}

int main (int argc, char **argv)
{
  (void)argv;
  if (argc > 1) {
    sigset_t mask, waiting;
    sigprocmask (SIG_BLOCK, 0, &mask);
    sigpending (&waiting);
    _exit (sigismember (&mask, SIGTERM) && !sigismember (&waiting, SIGTERM) ? 3 : 4);
  }
  setvbuf (stdout, 0, _IOLBF, 0);
  sigset_t set, none, pending;
  sigemptyset (&none);

  // The child unblocks what the parent blocks: the parent's signalfd still reads it.
  block (SIG_BLOCK, SIGUSR1);
  sigemptyset (&set);
  sigaddset (&set, SIGUSR1);
  int fd = signalfd (-1, &set, SFD_NONBLOCK);
  signal (SIGUSR1, count);
  if (!vfork ()) { sigprocmask (SIG_SETMASK, &none, 0); _exit (0); }
  wait (0);
  kill (getpid (), SIGUSR1);
  struct signalfd_siginfo info;
  printf ("signalfd reads %d, handler ran %d\n", read (fd, &info, sizeof info) == sizeof info, (int)caught);

  // The child blocks what the parent does not: the parent's handler still runs.
  block (SIG_UNBLOCK, SIGUSR1);
  caught = 0;
  if (!vfork ()) { block (SIG_BLOCK, SIGUSR1); _exit (0); }
  wait (0);
  kill (getpid (), SIGUSR1);
  usleep (20000);
  printf ("handler ran %d\n", (int)caught);

  // A pending signal of the parent stays with the parent, whatever the child unblocks.
  block (SIG_BLOCK, SIGTERM);
  block (SIG_BLOCK, SIGUSR1);
  caught = 0;
  kill (getpid (), SIGTERM);
  kill (getpid (), SIGUSR1);
  if (!vfork ()) { sigprocmask (SIG_SETMASK, &none, 0); _exit (7); }
  int status;
  wait (&status);
  sigpending (&pending);
  printf ("child exited %d, pending TERM %d USR1 %d\n", WIFEXITED (status) && WEXITSTATUS (status) == 7,
          sigismember (&pending, SIGTERM), sigismember (&pending, SIGUSR1));
  signal (SIGTERM, count);
  block (SIG_UNBLOCK, SIGTERM);
  block (SIG_UNBLOCK, SIGUSR1);
  usleep (20000);
  printf ("then handled %d\n", (int)caught);

  // A child that execs carries its own mask and none of the parent's pending signals.
  block (SIG_BLOCK, SIGTERM);
  signal (SIGTERM, SIG_DFL);
  kill (getpid (), SIGTERM);
  if (!vfork ()) {
    execl ("/proc/self/exe", "vfork-mask", "after-exec", (char *)0);
    _exit (127);
  }
  wait (&status);
  printf ("exec'd child ended normally %d\n", WIFEXITED (status) && WEXITSTATUS (status) == 3);
  signal (SIGTERM, count);
  block (SIG_UNBLOCK, SIGTERM);
  return 0;
}
