// covers: f:raise f:sigaltstack
#include <errno.h>
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static char *stack; static sigjmp_buf out;
static int inside(void *p) { return (char *)p >= stack && (char *)p < stack + 65536; }
static void on(int s) { char here[64]; memset(here, 1, sizeof here); stack_t now; sigaltstack(0, &now);
  printf("on alt %d flags %d\n", inside(here), now.ss_flags == SS_ONSTACK);
  stack_t n = { .ss_sp = stack, .ss_size = 65536 }; errno = 0; int r = sigaltstack(&n, 0); printf("change while on %d %d\n", r, errno == EPERM); }
static void info(int s, siginfo_t *si, void *u) { char here[64]; here[0] = si->si_signo; printf("info on alt %d %d\n", inside(here), here[0] == s); }
static void leave(int s) { siglongjmp(out, 1); }
int main(void) {
  stack = malloc(65536);
  stack_t old; sigaltstack(0, &old); printf("first %d\n", old.ss_flags == SS_DISABLE);
  stack_t n = { .ss_sp = stack, .ss_size = 100 }; setvbuf(stdout, 0, _IONBF, 0); int r = sigaltstack(&n, 0); printf("small %d %d\n", r, errno == ENOMEM);
  n.ss_size = 65536; n.ss_flags = 64; r = sigaltstack(&n, 0); printf("flags %d %d\n", r, errno == EINVAL);
  n.ss_flags = 0; printf("set %d\n", sigaltstack(&n, 0));
  sigaltstack(0, &old); printf("read back %d %d %d\n", old.ss_sp == stack, (int)old.ss_size, old.ss_flags);
  struct sigaction sa = {0}; sa.sa_handler = on; sa.sa_flags = SA_ONSTACK; sigaction(SIGUSR1, &sa, 0);
  raise(SIGUSR1); raise(SIGUSR1);
  sa.sa_flags = 0; sigaction(SIGUSR1, &sa, 0); raise(SIGUSR1);
  sa.sa_sigaction = info; sa.sa_flags = SA_ONSTACK | SA_SIGINFO; sigaction(SIGUSR2, &sa, 0); raise(SIGUSR2);
  sa.sa_handler = leave; sa.sa_flags = SA_ONSTACK; sigaction(SIGUSR1, &sa, 0);
  if (!sigsetjmp(out, 1)) raise(SIGUSR1);
  printf("left the handler\n");
  sigaltstack(0, &old); printf("off the stack %d\n", old.ss_flags);
  n.ss_flags = SS_DISABLE; printf("disable %d\n", sigaltstack(&n, 0));
  return 0;
}
