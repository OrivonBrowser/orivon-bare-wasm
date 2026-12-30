// A limit on processor time ends a program that only computes: it never calls the system again.
// covers: f:setrlimit b:25
// build: fork
// limit: 60
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include <sys/resource.h>
#include <sys/wait.h>
static volatile unsigned long sink;
static void spin(void) { for (unsigned long i = 1;; i++) sink += i ^ (sink >> 3); }
// A handler runs in a program that only computes at its next system call, so this one makes some.
static void spin_calling(void) { for (unsigned long i = 1;; i++) { sink += i; if (i % 100000 == 0) getppid(); } }
// Waits for the child at most 20 s of wall time, and says how it ended.
static void end(const char *what, pid_t p) {
  int s = 0;
  for (int i = 0; i < 200; i++) {
    pid_t r = waitpid(p, &s, WNOHANG);
    if (r == p) {
      if (WIFSIGNALED(s)) printf("%s: signal %d\n", what, WTERMSIG(s));
      else printf("%s: exit %d\n", what, WEXITSTATUS(s));
      return;
    }
    usleep(100000);
  }
  printf("%s: still running\n", what);
  kill(p, SIGKILL);
  waitpid(p, &s, 0);
}
static void on_xcpu(int s) { write(1, "caught SIGXCPU\n", 15); _exit(7); }
static pid_t child(rlim_t soft, rlim_t hard, int handle) {
  pid_t p = fork();
  if (p) return p;
  struct rlimit l = {soft, hard};
  if (setrlimit(RLIMIT_CPU, &l)) _exit(9);
  if (handle) signal(SIGXCPU, on_xcpu);
  if (handle) spin_calling();
  spin();
  return 0;
}
int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  end("default action", child(1, 3, 0));
  end("handled", child(1, 3, 1));
  pid_t p = fork();
  if (p == 0) { struct rlimit l = {1, 2}; setrlimit(RLIMIT_CPU, &l); signal(SIGXCPU, SIG_IGN); spin(); }
  end("ignored until the hard limit", p);
  return 0;
}
