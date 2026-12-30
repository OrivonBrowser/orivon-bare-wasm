// The floating-point environment: WebAssembly rounds to nearest and raises no exceptions. Each call returns, and arithmetic is as before.
// covers: f:feclearexcept f:feraiseexcept f:fetestexcept f:fegetround f:fesetround f:fegetenv f:fesetenv f:feholdexcept f:feupdateenv f:fegetexceptflag f:fesetexceptflag
// linux: no, a computer's processor rounds as asked and keeps flags
#include <errno.h>
#include <fenv.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
static volatile double one = 1, zero = 0, three = 3, huge = 1e308;
static void show(const char *what) {
  double a = one / three, b = -one / three;
  printf("%s: round=%d third=%.20g %.20g rint=%g %g lrint=%ld flags=%d\n", what, fegetround(), a, b, rint(2.5), nearbyint(-1.5), lrint(0.5), fetestexcept(FE_ALL_EXCEPT));
}
static void *th(void *a) { show("thread"); return a; }
int main(void) {
  printf("FE_TONEAREST=%d all=%d", FE_TONEAREST, FE_ALL_EXCEPT);
#ifdef FE_UPWARD
  printf(" has upward");
#endif
#ifdef FE_DIVBYZERO
  printf(" has divbyzero");
#endif
  putchar('\n');
  show("start");
  const int modes[] = { FE_TONEAREST, 0x400, 0x800, 0xc00, -1, 12345 };
  for (int i = 0; i < 6; i++) { int r = fesetround(modes[i]); printf("fesetround(%d) says %d\n", modes[i], r != 0); show("after"); }
  volatile double v = one / zero; v = huge * huge; v = zero / zero; v = one / three; (void)v;
  show("after overflow, divide by zero, invalid");
  fexcept_t f; fenv_t e, h;
  printf("raise %d %d clear %d\n", feraiseexcept(FE_ALL_EXCEPT), feraiseexcept(0), 0);
  show("raised");
  printf("test %d\n", fetestexcept(-1));
  printf("clear %d\n", feclearexcept(FE_ALL_EXCEPT));
  printf("getflag %d setflag %d\n", fegetexceptflag(&f, FE_ALL_EXCEPT), fesetexceptflag(&f, FE_ALL_EXCEPT));
  printf("getenv %d setenv %d dfl %d\n", fegetenv(&e), fesetenv(&e), fesetenv(FE_DFL_ENV));
  printf("hold %d update %d dfl %d\n", feholdexcept(&h), feupdateenv(&h), feupdateenv(FE_DFL_ENV));
  show("end");
  pthread_t t; pthread_create(&t, 0, th, 0); pthread_join(t, 0);
  return 0;
}
