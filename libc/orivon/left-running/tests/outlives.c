// What a program leaves running when it ends: it goes on in the same session and group, holds the streams, waits for its
// own children, takes signals and timers, and is adopted. The status is the first program's.
// build: fork
// linux: no, the sandbox ends with its first program and takes the rest along
// covers: f:fork f:getppid f:getsid f:getpgrp f:waitpid f:alarm f:pause
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t rang, hung;
static void on (int s) { if (s == SIGALRM) rang++; else hung++; }
static void nap (long ms) { struct timespec t = { ms / 1000, ms % 1000 * 1000000 }; while (nanosleep(&t, &t) && errno == EINTR); }
static void say (const char *what, int yes) { char b[120]; int n = snprintf(b, sizeof b, "%s: %s\n", what, yes ? "yes" : "NO"); if (write(1, b, n) != n) _exit(9); }

int main (void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  pid_t first = getpid(), sid = getsid(0), group = getpgrp();
  int gone[2], turn[2]; if (pipe(gone) || pipe(turn)) return 1;
  pid_t left = fork();
  if (left > 0) {
    // Ends at once, with a child running that never asked for a session of its own.
    close(gone[0]); close(turn[0]); close(turn[1]);
    say("the first program ends", 1);
    _exit(3);
  }
  close(gone[1]);
  signal(SIGALRM, on); signal(SIGHUP, on);
  char c; say("its end is the pipe's", read(gone[0], &c, 1) == 0);
  nap(900);
  say("another parent", getppid() != first);
  for (int i = 0; i < 100 && kill(first, 0) == 0; i++) nap(20);
  say("the first is gone", kill(first, 0) == -1 && errno == ESRCH);
  say("the same session", getsid(0) == sid);
  say("the same group", getpgrp() == group);
  say("no signal for it", hung == 0);
  alarm(1); pause(); say("a timer rings", rang == 1);
  pid_t own = fork();
  if (own == 0) { say("a child of what was left", 1); _exit(5); }
  int status; say("waits for its own", waitpid(own, &status, 0) == own && WIFEXITED(status) && WEXITSTATUS(status) == 5);
  // Two that outlive this one too, and take turns.
  if (fork() == 0) { close(turn[1]); while (read(turn[0], &c, 1) == 1); say("the second left", 1); if (fork() == 0) { nap(300); say("the last", 1); } _exit(0); }
  close(turn[0]);
  nap(300);
  say("ends too", write(turn[1], "x", 1) == 1);
  raise(SIGKILL);
  return 0;
}
