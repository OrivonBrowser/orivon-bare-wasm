// A guard against stack overflow: SIGSEGV's handler, on a stack of its own, leaves by siglongjmp, again and again, sigaltstack(2).
// build: fork
// env: ORIVON_NULL_CHECKS=1
// limit: 60
// covers: f:sigaltstack f:siglongjmp f:sigsetjmp f:sigaction b:54
#include "t.h"
#include <pthread.h>
#include <stdint.h>
static __thread sigjmp_buf out; static __thread char *alt; static volatile int on_alt, sig;
static void guard(int s, siginfo_t *si, void *c) { char here; sig = s; on_alt += &here >= alt && &here < alt + 65536; siglongjmp(out, 1); }
static int __attribute__((noinline)) down(int n) { volatile char pad[200]; pad[n % 200] = n; return down(n + 1) + pad[n % 100]; }
static int caught(int rounds) {
  alt = malloc(65536); stack_t ss = {.ss_sp = alt, .ss_size = 65536}; sigaltstack(&ss, 0);
  volatile int n = 0, sum = 0;
  for (volatile int i = 0; i < rounds; i++) { if (sigsetjmp(out, 1) == 0) down(0); else n++; char *p = malloc(1000); memset(p, i, 1000); sum += p[999] == (char)i; free(p); }
  sigset_t m; sigprocmask(SIG_BLOCK, 0, &m);
  return sum == rounds && !sigismember(&m, SIGSEGV) ? n : -1;
}
int main(void) {
  struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_sigaction = guard; sa.sa_flags = SA_SIGINFO | SA_ONSTACK; sigaction(SIGSEGV, &sa, 0); sigaction(SIGBUS, &sa, 0);
  int n = caught(30); SAY("overflows survived: %d, on the other stack %d, SIGSEGV %d", n, on_alt, sig == SIGSEGV);
  volatile char *volatile null = 0;
  n = 0; for (volatile int i = 0; i < 30; i++) if (sigsetjmp(out, 1) == 0) *null = 1; else n++;
  SAY("null writes survived: %d", n);
  return 0;
}
