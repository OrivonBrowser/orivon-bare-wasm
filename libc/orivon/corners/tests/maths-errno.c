// build: eh
// flags: -O2
// Maths says what is wrong in errno in a program the compiler has optimised, up to the very limit of each function and not before it.
// covers: f:exp f:exp2 f:expm1 f:log f:log10 f:log1p f:log2 f:pow f:sqrt f:fmod f:ldexp f:cosh f:sinh f:hypot f:atanh f:tgamma f:expl f:powl f:atanhl f:hypotf
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static const char *said(void) { return errno == 0 ? "0" : errno == EDOM ? "EDOM" : errno == ERANGE ? "ERANGE" : "other"; }
#define TRY(f, ...) (errno = 0, r = f(__VA_ARGS__), printf(#f "(" #__VA_ARGS__ ") %s\n", said()))

int main(int argc, char **argv) {
  volatile long double r;
  double one = argc, x[] = { -1, 0, 1, 709.7, 709.8, 710.4, 710.5, 1000, 1023.5, 1024, 1500, -708, -745.2, -1000, -1075, -1076, INFINITY, -INFINITY };
  for (int i = 0; i < (int)(sizeof x / sizeof *x); i++) {
    double v = x[i] * one;
    printf("%g\n", v);
    TRY(exp, v); TRY(exp2, v); TRY(expm1, v); TRY(log, v); TRY(log10, v); TRY(log1p, v); TRY(log2, v); TRY(sqrt, v); TRY(cosh, v); TRY(sinh, v);
    TRY(fmod, v, 0 * one); TRY(ldexp, v, 1024); TRY(pow, 2 * one, v); TRY(pow, v, -1 * one); TRY(hypot, v, 3 * one); TRY(hypotf, v, 3 * one); TRY(atanh, v); TRY(atanhl, v);
  }
  TRY(hypot, 1.7e308 * one, 1.7e308 * one); TRY(hypotf, 3e38f * one, 3e38f * one); TRY(coshf, 100 * one); TRY(coshf, 180 * one); TRY(sinhf, -180 * one);
  TRY(expl, 11356 * one); TRY(expl, 11357 * one); TRY(expl, 20000 * one); TRY(powl, 2 * one, 16384 * one); TRY(tgamma, 171 * one); TRY(tgamma, 172 * one);
}
