// build: fork
// A real-time signal sent to a new child is taken by its handler, whatever a signal 32 below it is set to.
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

static volatile sig_atomic_t caught;
static void count (int s) { (void)s; caught++; }

int main (void)
{
  setvbuf (stdout, 0, _IOLBF, 0);
  signal (SIGQUIT, SIG_IGN);
  signal (SIGRTMIN, count);
  int good = 0;
  for (int round = 0; round < 10; round++) {
    sigset_t set, old;
    sigemptyset (&set);
    sigaddset (&set, SIGRTMIN);
    pid_t pid = fork ();
    if (!pid) {
      for (int i = 0; i < 200 && !caught; i++) usleep (5000);
      _exit (caught ? 0 : 1);
    }
    kill (pid, SIGRTMIN);
    int status = 0;
    waitpid (pid, &status, 0);
    good += WIFEXITED (status) && WEXITSTATUS (status) == 0;
  }
  printf ("children that heard it %d\n", good);
  return 0;
}
