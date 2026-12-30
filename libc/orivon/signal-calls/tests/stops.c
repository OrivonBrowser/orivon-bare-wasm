// The signals that stop a program (signal(7)): stopped, continued, ignored, caught, blocked.
// build: fork
// covers: o:SIGTSTP o:SIGTTIN o:SIGTTOU
#include <sys/wait.h>
#include <time.h>
#include "t.h"

#define S(x) {#x, x}
static const struct { const char *name; int sig; } all[] = {
  S(SIGTSTP), S(SIGTTIN), S(SIGTTOU), S(SIGSTOP)};
static volatile int got;
static void h(int s) { got = s; }

static void end(int status) {
  if (WIFEXITED(status)) printf("exit %d", WEXITSTATUS(status));
  else if (WIFSIGNALED(status)) printf("killed by %d", WTERMSIG(status));
  else if (WIFSTOPPED(status)) printf("stopped by %d", WSTOPSIG(status));
  else printf("status?");
}

/* mode: 0 default, 1 ignored, 2 caught, 3 blocked and caught, 4 sent by the parent with the default action */
static void run(int i, int mode) {
  int sig = all[i].sig, p[2], status; char c;
  pipe(p);
  pid_t pid = fork();
  if (pid == 0) {
    close(p[0]); setpgid(0, 0); got = 0;
    signal(sig, mode == 1 ? SIG_IGN : mode >= 2 && mode <= 3 ? h : SIG_DFL);
    sigset_t s, pend; sigemptyset(&s); sigaddset(&s, sig);
    if (mode == 3) sigprocmask(SIG_BLOCK, &s, NULL);
    if (mode == 4) { write(p[1], "r", 1); for (time_t end = time(0) + 3; time(0) < end;) usleep(10000); _exit(9); }
    if (raise(sig)) _exit(8);
    /* One that was stopped and goes on ends a moment later: who waits for the continuing would find it ended. */
    if (mode == 0) usleep(300000);
    if (mode == 3) {
      sigpending(&pend);
      int was = sigismember(&pend, sig), early = got;
      sigprocmask(SIG_UNBLOCK, &s, NULL);
      _exit(was == 1 && !early && got == sig ? 3 : 4);
    }
    _exit(mode == 2 ? (got == sig ? 2 : 5) : 0);
  }
  setpgid(pid, pid);
  close(p[1]);
  if (mode == 4) { read(p[0], &c, 1); if (kill(pid, sig)) printf("(kill failed)"); }
  close(p[0]);
  waitpid(pid, &status, WUNTRACED); end(status);
  if (WIFSTOPPED(status)) {
    kill(pid, SIGCONT);
    waitpid(pid, &status, WCONTINUED); printf(" %s", WIFCONTINUED(status) ? "continued" : "(no continue)");
    if (WIFCONTINUED(status)) waitpid(pid, &status, 0);
    printf(" then "); end(status);
  }
}

int main(void) {
  alarm(60);
  for (int i = 0; i < (int)(sizeof all / sizeof *all); i++) {
    printf("%s=%d default: ", all[i].name, all[i].sig); fflush(stdout); run(i, 0);
    if (all[i].sig != SIGSTOP) {
      printf("; ignored: "); fflush(stdout); run(i, 1);
      printf("; caught: "); fflush(stdout); run(i, 2);
      printf("; blocked: "); fflush(stdout); run(i, 3);
    }
    printf("; from parent: "); fflush(stdout); run(i, 4);
    putchar('\n'); fflush(stdout);
  }
  return 0;
}
