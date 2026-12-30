// build: fork
// A blocked signal sent to a program while it execs stays pending for the new one: it neither ends it nor is lost.
// covers: f:read
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

int main (int argc, char **argv)
{
  sigset_t set, pending;
  sigemptyset (&set);
  sigaddset (&set, SIGTERM);
  sigaddset (&set, SIGCHLD);
  if (argc > 1) {
    // Wait for the sender to be done, then both must be here.
    char c;
    if (read (0, &c, 1) != 0) _exit (2);
    sigpending (&pending);
    _exit (sigismember (&pending, SIGTERM) && sigismember (&pending, SIGCHLD) ? 0 : 1);
  }
  setvbuf (stdout, 0, _IOLBF, 0);
  // Blocked from the start, so there is no moment a child has them unblocked.
  sigprocmask (SIG_BLOCK, &set, 0);
  int good = 0;
  for (int round = 0; round < 20; round++) {
    int done[2];
    pipe (done);
    pid_t pid = fork ();
    if (!pid) {
      dup2 (done[0], 0);
      close (done[0]);
      close (done[1]);
      // Files that the exec has to close keep it busy.
      for (int i = 0; i < 40; i++) {
        char name[32];
        snprintf (name, sizeof name, "exec-blocked.%d", i);
        int fd = open (name, O_WRONLY | O_CREAT | O_CLOEXEC, 0600);
        write (fd, name, sizeof name);
      }
      execl ("/proc/self/exe", "exec-blocked", "new", (char *)0);
      _exit (127);
    }
    close (done[0]);
    // Sent from the start of the child to well into its exec.
    usleep (round * 300);
    for (int i = 0; i < 200; i++) {
      kill (pid, SIGTERM);
      kill (pid, SIGCHLD);
      usleep (200);
    }
    close (done[1]);
    int status = 0;
    waitpid (pid, &status, 0);
    good += WIFEXITED (status) && WEXITSTATUS (status) == 0;
  }
  printf ("rounds that kept both %d\n", good);
  return 0;
}
