// syscall() with every number and nothing to work on: each returns, none ends the program.
// build: fork
// linux: no, the answers to a call with nothing to work on differ by kernel
// limit: 120
// covers: f:syscall l:10
#include "common.h"
#include <sys/syscall.h>

static int skipped(int n) {
#ifdef SYS_exit
  if (n == SYS_exit) return 1;
#endif
#ifdef SYS_exit_group
  if (n == SYS_exit_group) return 1;
#endif
#ifdef SYS_fork
  if (n == SYS_fork) return 1;
#endif
#ifdef SYS_vfork
  if (n == SYS_vfork) return 1;
#endif
#ifdef SYS_clone
  if (n == SYS_clone) return 1;
#endif
#ifdef SYS_clone3
  if (n == SYS_clone3) return 1;
#endif
#ifdef SYS_pause
  if (n == SYS_pause) return 1;
#endif
#ifdef SYS_rt_sigsuspend
  if (n == SYS_rt_sigsuspend) return 1;
#endif
#ifdef SYS_rt_sigreturn
  if (n == SYS_rt_sigreturn) return 1;
#endif
#ifdef SYS_vhangup
  if (n == SYS_vhangup) return 1;
#endif
  return 0;
}

int main(void) {
  int died = 0, hung = 0, answered = 0, nosys = 0;
  for (int n = 0; n < 480; n++) {
    // These end, stop or copy the program, or wait for ever by their own meaning.
    if (skipped(n)) continue;
    int p[2];
    if (pipe(p)) return 1;
    fflush(stdout);
    pid_t c = fork();
    if (c == 0) {
      close(p[0]);
      alarm(3);
      // Descriptors 0 to 2 are closed: a call that reads or waits on them would else wait for the test.
      close(0);
      errno = 0;
      long r = syscall(n, -1L, 0L, 0L, 0L, 0L, 0L);
      int v = r == -1 && errno == ENOSYS;
      if (write(p[1], &v, sizeof v) < 0) {}
      _exit(0);
    }
    close(p[1]);
    int st = 0, v = 0;
    waitpid(c, &st, 0);
    if (read(p[0], &v, sizeof v) == sizeof v) { answered++; nosys += v; }
    else if (WIFSIGNALED(st) && WTERMSIG(st) == SIGALRM) { hung++; printf("hung %d\n", n); }
    else { died++; printf("died %d: %s %d\n", n, WIFSIGNALED(st) ? "signal" : "exit", WIFSIGNALED(st) ? WTERMSIG(st) : WEXITSTATUS(st)); }
    close(p[0]);
  }
  printf("died %d hung %d, answered some %d\n", died, hung, answered > 400);
  return 0;
}
