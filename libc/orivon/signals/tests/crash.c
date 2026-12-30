// build: fork
// covers: f:sigaction f:signal
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
static void on(int s) { printf("handler %d\n", s == SIGSEGV ? 11 : s == SIGFPE ? 8 : s); fflush(stdout); _exit(40 + s); }
static void back(int s, siginfo_t *si, void *u) { write(1, "info\n", 5); signal(s, SIG_DFL); }
static volatile int zero; static volatile char *far = (char *)0xfffffff0;
static int recurse(int n) { volatile char b[1024]; b[0] = n; return n == -1 ? b[0] : recurse(n + 1) + b[0]; }
static void run(const char *name, void (*crash)(void), int sig, int how) {
  fflush(stdout);
  pid_t c = fork();
  if (!c) {
    if (how == 1) signal(sig, on);
    if (how == 2) { struct sigaction sa = {0}; sa.sa_sigaction = back; sa.sa_flags = SA_SIGINFO; sigaction(sig, &sa, 0); }
    crash(); _exit(0);
  }
  int st; waitpid(c, &st, 0);
  printf("%s %d: signaled %d by it %d exited %d\n", name, how, WIFSIGNALED(st) != 0, WIFSIGNALED(st) && WTERMSIG(st) == sig, WIFEXITED(st) ? WEXITSTATUS(st) : -1);
}
static void segv(void) { *far = 1; }
static void fpe(void) { printf("%d\n", 7 / zero); }
int main(void) {
  for (int how = 0; how < 3; how++) { run("segv", segv, SIGSEGV, how); run("fpe", fpe, SIGFPE, how); }
  return 0;
}
