// flags: -fmath-errno
// native: -lm
// covers: f:log f:exp f:pow f:sqrt f:asin f:fmod f:sinh f:cosh f:atanh f:log10 f:log1p f:log2 f:hypot f:tgamma f:lgamma f:remainder f:ldexp f:scalbn f:expm1 f:exp2 f:acosh f:y0 f:y1 f:yn h:math.h
// What the functions of maths leave in errno: EDOM where the argument has no answer, ERANGE where the answer is a pole or past the largest number,
// and nothing where all is well, an infinite or no number was given, or another function was asked for on the way.
#include <errno.h>
#include <math.h>
#include <stdio.h>

static const char *said(int e) { return e == 0 ? "-" : e == EDOM ? "EDOM" : e == ERANGE ? "ERANGE" : "?"; }
static volatile double vd; static volatile float vf; static volatile long double vl;
#define D(what) (errno = 0, vd = what, printf("%s: %s %s\n", #what, said(errno), isnan(vd) ? "nan" : isinf(vd) ? vd > 0 ? "inf" : "-inf" : vd == 0 ? "0" : "number"))
#define F(what) (errno = 0, vf = what, printf("%s: %s\n", #what, said(errno)))
#define L(what) (errno = 0, vl = what, printf("%s: %s\n", #what, said(errno)))

int main(void) {
  printf("%d\n", !!(math_errhandling & MATH_ERRNO));
  volatile double z = 0, m = -1, o = 1, b = 1e308, i = INFINITY, n = NAN, h = 0.5, t = 2;
  D(log(z)); D(log(m)); D(log(i)); D(log(n)); D(log(o)); D(log2(z)); D(log2(m)); D(log10(z)); D(log10(m)); D(log1p(m)); D(log1p(-t)); D(log1p(h));
  D(sqrt(m)); D(sqrt(z)); D(sqrt(i)); D(sqrt(n)); D(sqrt(-i));
  D(exp(b)); D(exp(-b)); D(exp(i)); D(exp(-i)); D(exp(o)); D(exp2(b)); D(exp2(t)); D(expm1(b)); D(expm1(-b)); D(expm1(i)); D(expm1(h));
  D(pow(z, m)); D(pow(b, t)); D(pow(m, h)); D(pow(t, t)); D(pow(b, -t)); D(pow(i, t)); D(pow(z, t)); D(pow(n, z));
  D(acos(t)); D(asin(-t)); D(acos(o)); D(acos(n)); D(asin(h)); D(acosh(h)); D(acosh(t)); D(atanh(o)); D(atanh(m)); D(atanh(t)); D(atanh(h)); D(asinh(t));
  D(sinh(b)); D(sinh(-b)); D(sinh(i)); D(sinh(h)); D(sinh(710.0 * o)); D(cosh(b)); D(cosh(i)); D(cosh(o)); D(cosh(710.0 * o)); D(tanh(b));
  D(fmod(o, z)); D(fmod(i, o)); D(fmod(o, t)); D(fmod(n, z)); D(remainder(o, z)); D(remainder(i, t)); D(remainder(t, o));
  D(hypot(b, b)); D(hypot(b * 1.7, b * 1.7)); D(hypot(i, n)); D(hypot(o, t));
  D(tgamma(z)); D(tgamma(m)); D(tgamma(172.0 * o)); D(tgamma(b)); D(tgamma(5 * o)); D(tgamma(i)); D(tgamma(h));
  D(lgamma(z)); D(lgamma(m)); D(lgamma(b)); D(lgamma(t)); D(lgamma(h)); D(lgamma(i));
  D(ldexp(b, 99)); D(ldexp(o, -2000)); D(ldexp(o, 3)); D(ldexp(z, 9)); D(ldexp(i, 9)); D(scalbn(b, 99)); D(scalbn(o, 5));
  D(y0(z)); D(y1(z)); D(yn(2, z)); D(sin(o)); D(cos(b)); D(atan2(z, z)); D(cbrt(m)); D(erf(b));
  F(logf(z)); F(logf(m)); F(sqrtf(m)); F(expf(b)); F(powf(m, h)); F(powf(z, m)); F(acosf(t)); F(asinf(t)); F(fmodf(o, z)); F(sinhf(999.0 * o)); F(coshf(999.0 * o)); F(atanhf(o)); F(log10f(z)); F(log1pf(m)); F(hypotf(3e38 * o, 3e38 * o)); F(tgammaf(50 * o)); F(tgammaf(h)); F(ldexpf(o, 200)); F(expm1f(999 * o)); F(logf(o)); F(expf(o)); F(sqrtf(t));
  L(logl(z)); L(logl(m)); L(sqrtl(m)); L(powl(m, h)); L(acosl(t)); L(asinl(t)); L(fmodl(o, z)); L(logl(o)); L(sqrtl(t)); L(expl(o)); L(powl(t, t));
  return 0;
}
