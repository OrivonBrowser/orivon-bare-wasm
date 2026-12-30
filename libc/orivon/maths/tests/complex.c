// The complex functions on their branch cuts and at zero and infinity: which side each takes, as Annex G of the C standard says.
// covers: f:cabs f:cabsf f:cabsl f:cacos f:cacosf f:cacosh f:cacoshf f:cacoshl f:cacosl f:carg f:cargf f:cargl f:casin f:casinf f:casinh f:casinhf f:casinhl f:casinl f:catan f:catanf f:catanh f:catanhf f:catanhl f:catanl f:ccos f:ccosf f:ccosh f:ccoshf f:ccoshl f:ccosl f:cexp f:cexpf f:cexpl f:cimag f:cimagf f:cimagl f:clog f:clogf f:clogl f:conj f:conjf f:conjl f:cpow f:cpowf f:cpowl f:cproj f:cprojf f:cprojl f:creal f:crealf f:creall f:csin f:csinf f:csinh f:csinhf f:csinhl f:csinl f:csqrt f:csqrtf f:csqrtl f:ctan f:ctanf f:ctanh f:ctanhf f:ctanhl f:ctanl
// native: -m32 -msse2 -mfpmath=sse
#define _GNU_SOURCE
#include <errno.h>
#include <complex.h>
#include <float.h>
#include <math.h>
#include <string.h>
#include <stdio.h>
static void num(double v, int digits) {
  if (isnan(v)) printf(" nan"); else if (isinf(v)) printf(v > 0 ? " inf" : " -inf"); else if (v == 0) printf(signbit(v) ? " -0" : " 0"); else printf(" %.*g", digits, v);
}
/* Annex G leaves a sign open beside a NaN, in exp(-inf, -inf) and in a power, which is made of exp and log: those are not compared */
static void show(const char *name, double re, double im, int digits, double x, double y) {
  int open = isnan(re) || isnan(im) || (strcmp(name, "exp") == 0 && isinf(x) && isinf(y)) || strcmp(name, "pow") == 0;
  if (strcmp(name, "acosh") == 0 && x == 0 && isnan(y)) im = NAN;
  if (strcmp(name, "pow") == 0 && fabs(re) < 1e-12 * fabs(im)) re = 0;
  if (open) { if (re == 0 || isinf(re)) re = fabs(re); if (im == 0 || isinf(im)) im = fabs(im); }
  printf(" %s", name); num(re, digits); num(im, digits); printf(";");
}
#define SHOW(name, r, digits) do { __typeof__(r) r_ = (r); show(name, (double)__real__ r_, (double)__imag__ r_, digits, (double)x, (double)y); } while (0)
#define ALL(T, S, digits) do { \
  T x = xs[i], y = ys[i]; _Complex T z = __builtin_complex(x, y); \
  printf(#S "(%g,%g):", (double)x, (double)y); \
  SHOW("sqrt", csqrt##S(z), digits); SHOW("log", clog##S(z), digits); SHOW("exp", cexp##S(z), digits); \
  SHOW("asin", casin##S(z), digits); SHOW("acos", cacos##S(z), digits); SHOW("atan", catan##S(z), digits); \
  SHOW("asinh", casinh##S(z), digits); SHOW("acosh", cacosh##S(z), digits); SHOW("atanh", catanh##S(z), digits); \
  SHOW("sin", csin##S(z), digits); SHOW("cos", ccos##S(z), digits); SHOW("tan", ctan##S(z), digits); \
  SHOW("sinh", csinh##S(z), digits); SHOW("cosh", ccosh##S(z), digits); SHOW("tanh", ctanh##S(z), digits); \
  SHOW("proj", cproj##S(z), digits); SHOW("conj", conj##S(z), digits); SHOW("pow", cpow##S(z, __builtin_complex((T)0.5, (T)0)), digits); \
  printf(" abs"); num((double)cabs##S(z), digits); printf(" arg"); num((double)carg##S(z), digits); printf(" re"); num((double)creal##S(z), digits); printf(" im"); num((double)cimag##S(z), digits); putchar('\n'); } while (0)
int main(void) {
  /* on every cut, both sides, at the branch points, at zeros, infinities and NaNs */
  const double v[][2] = { {2,0}, {2,-0.0}, {-2,0}, {-2,-0.0}, {0,2}, {-0.0,2}, {0,-2}, {-0.0,-2}, {0.5,0}, {-0.5,-0.0}, {0,0.5}, {-0.0,-0.5},
    {1,0}, {-1,0}, {-1,-0.0}, {0,1}, {0,-1}, {-0.0,1}, {0,0}, {0,-0.0}, {-0.0,0}, {-0.0,-0.0}, {3,4}, {-3,4}, {-3,-4}, {3,-4},
    {INFINITY,0}, {-INFINITY,0}, {0,INFINITY}, {0,-INFINITY}, {INFINITY,INFINITY}, {-INFINITY,INFINITY}, {INFINITY,-INFINITY}, {-INFINITY,-INFINITY}, {1,INFINITY}, {INFINITY,1}, {-INFINITY,1}, {1,-INFINITY},
    {NAN,0}, {0,NAN}, {NAN,1}, {1,NAN}, {NAN,NAN}, {INFINITY,NAN}, {NAN,INFINITY}, {-INFINITY,NAN},
    {1e300,1e300}, {1e-300,1e-300}, {1e300,1}, {1,1e300}, {710,1}, {-710,1}, {1,710}, {40,1}, {1,40}, {1e-10,1}, {1,1e-10}, {1e8,-1e8} };
  const int n = sizeof v / sizeof *v;
  double xs[80], ys[80]; for (int i = 0; i < n; i++) { xs[i] = v[i][0]; ys[i] = v[i][1]; }
  for (int i = 0; i < n; i++) ALL(double, , 12);
  for (int i = 0; i < n; i++) { if (fabs(xs[i]) == 1e300 || fabs(ys[i]) == 1e300 || fabs(xs[i]) == 1e-300) continue; ALL(float, f, 5); }
  for (int i = 0; i < n; i++) ALL(long double, l, 12);
  return 0;
}
