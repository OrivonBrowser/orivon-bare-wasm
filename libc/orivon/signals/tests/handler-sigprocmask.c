// A handler that blocks signals and restores the mask with sigprocmask leaves its own signal deliverable afterwards,
// in the forms real programs write: block all and restore, and unblock all on the way out.
// covers: f:sigismember
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static volatile sig_atomic_t caught;

static void block_restore (int s)
{
  (void)s;
  sigset_t all, old;
  sigfillset (&all);
  sigprocmask (SIG_BLOCK, &all, &old);
  caught++;
  sigprocmask (SIG_SETMASK, &old, 0);
}

static void unblock_all (int s)
{
  (void)s;
  sigset_t all, none;
  sigfillset (&all);
  sigemptyset (&none);
  sigprocmask (SIG_SETMASK, &all, 0);
  caught++;
  sigprocmask (SIG_SETMASK, &none, 0);
}

static void with_thread_mask (int s)
{
  (void)s;
  sigset_t all, old;
  sigfillset (&all);
  pthread_sigmask (SIG_SETMASK, &all, &old);
  caught++;
  pthread_sigmask (SIG_SETMASK, &old, 0);
}

static void install (int sig, void (*handler)(int), int flags)
{
  struct sigaction act;
  memset (&act, 0, sizeof act);
  act.sa_handler = handler;
  act.sa_flags = flags;
  sigaction (sig, &act, 0);
}

static void send_three (const char *name, void (*handler)(int))
{
  caught = 0;
  install (SIGUSR1, handler, 0);
  for (int i = 0; i < 3; i++) kill (getpid (), SIGUSR1);
  for (int i = 0; i < 100 && caught < 3; i++) usleep (1000);
  sigset_t now;
  sigprocmask (SIG_BLOCK, 0, &now);
  printf ("%s: caught %d, blocked afterwards %d\n", name, (int)caught, sigismember (&now, SIGUSR1));
}

int main (void)
{
  setvbuf (stdout, 0, _IOLBF, 0);
  send_three ("block and restore", block_restore);
  send_three ("unblock all on the way out", unblock_all);
  send_three ("pthread_sigmask", with_thread_mask);

  // Raised by the program itself.
  caught = 0;
  install (SIGUSR2, block_restore, 0);
  for (int i = 0; i < 3; i++) raise (SIGUSR2);
  printf ("raise: caught %d\n", (int)caught);
  return 0;
}
