// build: fork
// setjmp, longjmp, sigsetjmp and siglongjmp: out of nested calls, from a handler, and the mask each restores.
// covers: f:longjmp f:raise f:siglongjmp f:sigprocmask
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static jmp_buf out;
static sigjmp_buf from_handler;

static void deep(int n) { if (n) deep(n - 1); else longjmp(out, 7); }
static void handler(int sig) { siglongjmp(from_handler, sig); }

static int blocked(int sig) {
  sigset_t now;
  sigprocmask(SIG_SETMASK, 0, &now);
  return sigismember(&now, sig);
}

int main(void) {
  volatile int tries = 0;
  int got = setjmp(out);
  if (got == 0) { tries = 1; deep(30); }
  printf("longjmp: %d, volatile %d\n", got, tries);

  got = _setjmp(out);
  if (got == 0) _longjmp(out, 0);
  printf("_longjmp of 0: %d\n", got);

  signal(SIGUSR1, handler);
  got = sigsetjmp(from_handler, 1);
  if (got == 0) { raise(SIGUSR1); printf("not reached\n"); }
  printf("from a handler: %s, mask restored: %d\n", got == SIGUSR1 ? "yes" : "no", !blocked(SIGUSR1));

  sigset_t set;
  sigemptyset(&set);
  sigaddset(&set, SIGUSR2);
  got = sigsetjmp(from_handler, 0);
  if (got == 0) { sigprocmask(SIG_BLOCK, &set, 0); siglongjmp(from_handler, 3); }
  printf("savesigs 0 keeps the new mask: %d %d\n", got, blocked(SIGUSR2));

  got = sigsetjmp(from_handler, 1);
  if (got == 0) { sigprocmask(SIG_UNBLOCK, &set, 0); siglongjmp(from_handler, 4); }
  printf("savesigs 1 puts it back: %d %d\n", got, blocked(SIGUSR2));

  pid_t child = vfork();
  if (child == 0) { execl("/nothing", "nothing", (char *)0); _exit(3); }
  int status = 0;
  waitpid(child, &status, 0);
  printf("vfork, exec, _exit: %d\n", WEXITSTATUS(status));
  return 0;
}
