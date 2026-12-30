// The time limit in one function: it calls sigsetjmp and then computes, and the handler jumps out of loops of every shape that call nothing, setjmp(3).
// limit: 90
// covers: f:sigsetjmp f:siglongjmp f:setitimer
#include "t.h"
static sigjmp_buf out;
static volatile unsigned long spin;
static volatile int zero, a[64];
static void late(int s) { siglongjmp(out, s); }
static void counts(int s) { spin = 0; zero = 1; }
#define F(n, ...) static __attribute__((noinline)) int f##n(void) { volatile int k = n; if (sigsetjmp(out, 1) == 0) { every(ITIMER_REAL, 1000, 0); __VA_ARGS__ } return k; }
F(1, for (;;) spin++;)
F(2, for (int i = 0;; i++) { if (a[i & 63]) spin++; else a[(i + 1) & 63] = 0; })
F(3, for (int i = 0;; i++) for (int j = 0; j < 50; j++) spin += a[j];)
F(4, int i = 0; while (!zero) { if (i++ & 1) continue; spin++; if (zero) break; })
F(5, do { switch (spin % 7) { case 0: spin += 3; break; case 1: spin++; case 2: spin += 2; break; default: spin += 5; } } while (!zero);)
F(6, for (int i = 0;; i++) { if (zero) getpid(); spin++; })
F(7, L: spin++; if (zero) return 0; goto L;)
F(8, unsigned x = 1; for (;;) { x = x * 3 + 1; if (x == 0x12345) zero = 0; })
F(9, double d = 1; while (d > 0) d = d * 1.0000001 + 1e-9;)
static void computes(void) { for (;;) spin++; }
F(10, computes();)
/* What was not changed after sigsetjmp has its value after the jump. */
static __attribute__((noinline)) int keep(int p, int q, double r) {
  int s = p * 3 + q; char b[32]; snprintf(b, 32, "%d", p);
  if (sigsetjmp(out, 1) == 0) { every(ITIMER_REAL, 1000, 0); for (;;) spin++; }
  return s + (int)r + atoi(b) + p - q;
}
/* Two places, the inner one taken; and a handler that only returns. */
static __attribute__((noinline)) int nested(void) {
  volatile int seen = 0;
  if (setjmp(out) == 0) { jmp_buf mine; if (setjmp(mine) == 0) { every(ITIMER_REAL, 1000, 0); for (;;) spin++; } seen = 100; }
  seen++; return seen;
}
static __attribute__((noinline)) int returns(void) {
  volatile int n = 0; jmp_buf j;
  if (setjmp(j)) n = 9;
  zero = 0; on(SIGALRM, counts, 0); every(ITIMER_REAL, 1000, 0); while (!zero) spin++; on(SIGALRM, late, 0); zero = 0;
  if (n < 1) { n++; longjmp(j, 1); }
  return n;
}
/* A function that calls nothing but setjmp. */
static jmp_buf plain;
static volatile sig_atomic_t set;
static void late_plain(int s) { if (set) longjmp(plain, 1); every(ITIMER_REAL, 1000, 0); }
static __attribute__((noinline)) int bare(void) { if (setjmp(plain) == 0) { set = 1; for (;;) spin++; } set = 0; return 1; }
int main(void) {
  on(SIGALRM, late, SA_NODEFER);
  int (*f[])(void) = {f1, f2, f3, f4, f5, f6, f7, f8, f9, f10}, bad = 0;
  for (int r = 0; r < 100; r++) for (int i = 0; i < 10; i++) bad += f[i]() != i + 1;
  SAY("1000 jumps, %d wrong", bad);
  bad = 0; for (int r = 0; r < 100; r++) bad += keep(r, 5, 6.5) != r * 5 + 6;
  SAY("values kept, %d wrong", bad);
  sigset_t s; sigemptyset(&s); sigaddset(&s, SIGALRM);
  int n = nested(); sigprocmask(SIG_UNBLOCK, &s, 0); SAY("nested %d, returns %d", n, returns());
  bad = 0; on(SIGALRM, late_plain, SA_NODEFER);
  for (int r = 0; r < 100; r++) { every(ITIMER_REAL, 1000, 0); bad += bare() != 1; }
  on(SIGALRM, late, SA_NODEFER); SAY("nothing but setjmp, %d wrong", bad);
  /* in main itself */
  volatile int i = 0; sigsetjmp(out, 1);
  if (i++ < 50) { every(ITIMER_REAL, 1000, 0); for (;;) spin++; }
  SAY("main %d", i);
  return 0;
}
