// What the maths functions answer at a domain, pole and range error. errno is not compared: musl sets none, and says so in math_errhandling.
// covers: f:acos f:asin f:acosh f:atanh f:log f:log2 f:log10 f:log1p f:sqrt f:pow f:exp f:exp2 f:exp10 f:expm1 f:cosh f:sinh f:fmod f:remainder f:tgamma f:lgamma f:sin f:cos f:tan f:logb f:ilogb f:ldexp f:scalbn f:fdim f:nextafter f:atan2 f:y0 f:y1 f:yn
// native: -m32 -msse2 -mfpmath=sse
#define _GNU_SOURCE
#include <errno.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#define E(x) do { errno = 0; volatile double r_ = (x); (void)errno; printf("%-26s %-5s\n", #x, isnan(r_) ? "nan" : isinf(r_) ? (r_ > 0 ? "inf" : "-inf") : r_ == 0 ? "0" : "num"); } while (0)
#define F(x) do { errno = 0; volatile float r_ = (x); (void)errno; printf("%-26s %-5s\n", #x, isnan(r_) ? "nan" : isinf(r_) ? "inf" : r_ == 0 ? "0" : "num"); } while (0)
int main(void) {
  volatile double z = 0, one = 1, two = 2, big = 1e308, inf = INFINITY, m = -1;
  E(acos(two)); E(asin(two)); E(acosh(z)); E(atanh(two)); E(atanh(one)); E(log(z)); E(log(m)); E(log2(z)); E(log10(m)); E(log1p(m)); E(log1p(-two)); E(sqrt(m));
  E(pow(m, 0.5)); E(pow(z, m)); E(pow(big, two)); E(pow(two, -big)); E(exp(big)); E(exp(-big)); E(exp2(big)); E(exp10(big)); E(expm1(big)); E(cosh(big)); E(sinh(-big));
  E(fmod(one, z)); E(fmod(inf, one)); E(remainder(one, z)); E(tgamma(z)); E(tgamma(m)); E(tgamma(big)); E(lgamma(z)); E(lgamma(m)); E(lgamma(big)); E(sin(inf)); E(cos(inf)); E(tan(inf));
  E(logb(z)); E(ilogb(z) == FP_ILOGB0); E(hypot(big, big)); E(ldexp(big, 10)); E(ldexp(1.0, -5000)); E(scalbn(big, 10)); E(fdim(big, -big)); E(nextafter(DBL_MAX, inf)); E(atan2(z, z)); E(y0(z)); E(y1(m)); E(yn(2, z));
  F(acosf(2)); F(logf(0)); F(logf(-1)); F(sqrtf(-1)); F(powf(10, 100)); F(expf(1000)); F(fmodf(1, 0)); F(tgammaf(0)); F(sinf(INFINITY));
  return 0;
}
