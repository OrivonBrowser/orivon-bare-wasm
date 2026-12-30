// build: fork
// What a vfork child does to its signal handlers before it execs is its own: the parent's stay, as they do on Linux.
// covers: f:sigaction
#define _GNU_SOURCE
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
static volatile int got;
static void h(int s) { got++; }
int main(void) {
  struct sigaction a; memset(&a, 0, sizeof a); a.sa_handler = h; sigaction(SIGVTALRM, &a, 0);
  pid_t pid = vfork();
  if (!pid) { struct sigaction d; memset(&d, 0, sizeof d); d.sa_handler = SIG_DFL; sigaction(SIGVTALRM, &d, 0); execlp("true", "true", (char *)0); _exit(127); }
  waitpid(pid, 0, 0);
  struct sigaction now; sigaction(SIGVTALRM, 0, &now);
  printf("handler kept: %d\n", now.sa_handler == h); fflush(stdout);
  raise(SIGVTALRM);
  printf("handled: %d\n", got);
  return 0;
}
