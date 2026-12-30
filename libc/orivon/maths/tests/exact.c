// The maths functions with one right answer each, over the same million-odd arguments as Linux, and what they say of special values.
// covers: f:ceil f:ceilf f:ceill f:floor f:floorf f:floorl f:round f:roundf f:roundl f:trunc f:truncf f:truncl f:rint f:rintf f:rintl f:nearbyint f:nearbyintf f:nearbyintl f:fabs f:fabsf f:fabsl f:logb f:logbf f:logbl f:sqrt f:sqrtf f:sqrtl f:copysign f:copysignf f:copysignl f:fdim f:fdimf f:fdiml f:fmax f:fmaxf f:fmaxl f:fmin f:fminf f:fminl f:fmod f:fmodf f:fmodl f:remainder f:remainderf f:remainderl f:nextafter f:nextafterf f:nextafterl f:ilogb f:ilogbf f:ilogbl f:lrint f:lrintf f:lrintl f:llrint f:llrintf f:llrintl f:lround f:lroundf f:lroundl f:llround f:llroundf f:llroundl f:fma f:fmaf f:fmal f:frexp f:frexpf f:frexpl f:ldexp f:ldexpf f:ldexpl f:scalbn f:scalbnf f:scalbnl f:scalbln f:scalblnf f:scalblnl f:modf f:modff f:modfl f:remquo f:remquof f:remquol f:nan f:nanf f:nanl f:nexttoward f:nexttowardf f:nexttowardl f:drem f:dremf f:scalb f:scalbf f:significand f:significandf f:finite f:finitef
// native: -m32 -msse2 -mfpmath=sse
#define _GNU_SOURCE
#include <errno.h>
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint64_t s; static uint64_t rn(void) { uint64_t z = (s += 0x9e3779b97f4a7c15ull); z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull; z = (z ^ (z >> 27)) * 0x94d049bb133111ebull; return z ^ (z >> 31); }
static const double sp[] = { 0.0, -0.0, 1, -1, 0.5, -0.5, 1.5, -1.5, 2.5, -2.5, 3, -7, INFINITY, -INFINITY, NAN, -NAN, 0x1p-1074, -0x1p-1074, 0x1p-1022, 0x0.fffffffffffffp-1022, DBL_MAX, -DBL_MAX, FLT_MAX, 0x1p-149, 0x1p-126, 0x1.fffffffffffffp-2, 0x1.0000000000001p-1,
  0x1p23, 0x1.000002p23, 0x1p52, 0x1.0000000000001p52, 4503599627370495.5, 0x1p53, 0x1p62, 0x1p63, -0x1p63, 0x1p64, 2147483647.0, 2147483647.5, -2147483648.5, 2147483648.0, 1e300, 1e-300 };
#define NS (int)(sizeof sp / sizeof *sp)
static double pick(int i, int j) {
  if (i < NS * NS) return j ? sp[i / NS] : sp[i % NS];
  int k = rn() % 10; union { uint64_t u; double d; } v = { rn() };
  if (k < 3) return v.d; union { uint32_t u; float f; } w = { (uint32_t)rn() }; if (k < 5) return w.f;
  if (k < 8) return (double)((int64_t)(rn() % 2000001) - 1000000) / (1 << (rn() % 8));
  return sp[rn() % NS];
}
static uint64_t h;
static void mix(uint64_t v) { h = (h ^ v) * 1099511628211ull; }
static void md(double d) { uint64_t u; memcpy(&u, &d, 8); if (isnan(d)) u = 0x7ff8; mix(u); }
static void mf(float d) { uint32_t u; memcpy(&u, &d, 4); if (isnan(d)) u = 0x7fc0; mix(u); }
/* long double has another width on each machine: for arguments that were doubles these results are doubles on both */
static void ml(long double l) { md((double)l); mix(isfinite(l) && (long double)(double)l != l); }
/* which zero fmax and fmin give for -0 and +0 is each library's choice */
static double z(double d) { return d == 0 ? 0 : d; }
/* results that are rounded to the width of long double: the same as a float */
static void mr(long double l) { mf((float)l); }
#define N 200000
#define RUN(name, body) do { s = 5; h = 1469598103934665603ull; for (int i = 0; i < N; i++) { double a = pick(i, 0), b = pick(i, 1); float fa = a, fb = b; long double la = a, lb = b; (void)b; (void)fb; (void)lb; (void)fa; (void)la; body; } printf("%-12s %016llx\n", name, (unsigned long long)h); } while (0)
int main(void) {
  RUN("ceil", md(ceil(a))); RUN("ceilf", mf(ceilf(fa))); RUN("ceill", ml(ceill(la)));
  RUN("floor", md(floor(a))); RUN("floorf", mf(floorf(fa))); RUN("floorl", ml(floorl(la)));
  RUN("round", md(round(a))); RUN("roundf", mf(roundf(fa))); RUN("roundl", ml(roundl(la)));
  RUN("trunc", md(trunc(a))); RUN("truncf", mf(truncf(fa))); RUN("truncl", ml(truncl(la)));
  RUN("rint", md(rint(a))); RUN("rintf", mf(rintf(fa))); RUN("rintl", ml(rintl(la)));
  RUN("nearbyint", md(nearbyint(a))); RUN("nearbyintf", mf(nearbyintf(fa))); RUN("nearbyintl", ml(nearbyintl(la)));
  RUN("fabs", md(fabs(a))); RUN("fabsf", mf(fabsf(fa))); RUN("fabsl", ml(fabsl(la)));
  RUN("logb", md(logb(a))); RUN("logbf", mf(logbf(fa))); RUN("logbl", ml(logbl(la)));
  RUN("sqrt", md(sqrt(a))); RUN("sqrtf", mf(sqrtf(fa))); RUN("sqrtl", mr(sqrtl(la)));
  RUN("copysign", md(copysign(a, b))); RUN("copysignf", mf(copysignf(fa, fb))); RUN("copysignl", ml(copysignl(la, lb)));
  RUN("fdim", md(fdim(a, b))); RUN("fdimf", mf(fdimf(fa, fb))); { int bad = 0; s = 5; for (int i = 0; i < N; i++) { long double a = pick(i, 0), b = pick(i, 1), r = fdiml(a, b); bad += isnan(a) || isnan(b) ? !isnan(r) : r != (a > b ? a - b : 0); } printf("fdiml wrong %d\n", bad); }
  RUN("fmax", md(z(fmax(a, b)))); RUN("fmaxf", mf(z(fmaxf(fa, fb)))); RUN("fmaxl", mr(z(fmaxl(la, lb))));
  RUN("fmin", md(z(fmin(a, b)))); RUN("fminf", mf(z(fminf(fa, fb)))); RUN("fminl", mr(z(fminl(la, lb))));
  RUN("fmod", md(fmod(a, b))); RUN("fmodf", mf(fmodf(fa, fb))); RUN("fmodl", ml(fmodl(la, lb)));
  RUN("remainder", md(remainder(a, b))); RUN("remainderf", mf(remainderf(fa, fb))); RUN("remainderl", ml(remainderl(la, lb)));
  RUN("nextafter", md(nextafter(a, b))); RUN("nextafterf", mf(nextafterf(fa, fb))); 
  RUN("ilogb", mix(ilogb(a)));
  RUN("ilogbf", mix(ilogbf(fa)));
  RUN("ilogbl", mix(ilogbl(la)));
  RUN("lrint", if (isfinite(a) && fabsl(a) < 0x1p30) mix((uint64_t)lrint(a)));
  RUN("lrintf", if (isfinite(fa) && fabsl(fa) < 0x1p30) mix((uint64_t)lrintf(fa)));
  RUN("lrintl", if (isfinite(la) && fabsl(la) < 0x1p30) mix((uint64_t)lrintl(la)));
  RUN("llrint", if (isfinite(a) && fabsl(a) < 0x1p62) mix((uint64_t)llrint(a)));
  RUN("llrintf", if (isfinite(fa) && fabsl(fa) < 0x1p62) mix((uint64_t)llrintf(fa)));
  RUN("llrintl", if (isfinite(la) && fabsl(la) < 0x1p62) mix((uint64_t)llrintl(la)));
  RUN("lround", if (isfinite(a) && fabsl(a) < 0x1p30) mix((uint64_t)lround(a)));
  RUN("lroundf", if (isfinite(fa) && fabsl(fa) < 0x1p30) mix((uint64_t)lroundf(fa)));
  RUN("lroundl", if (isfinite(la) && fabsl(la) < 0x1p30) mix((uint64_t)lroundl(la)));
  RUN("llround", if (isfinite(a) && fabsl(a) < 0x1p62) mix((uint64_t)llround(a)));
  RUN("llroundf", if (isfinite(fa) && fabsl(fa) < 0x1p62) mix((uint64_t)llroundf(fa)));
  RUN("llroundl", if (isfinite(la) && fabsl(la) < 0x1p62) mix((uint64_t)llroundl(la)));
  /* fma rounds once */
  RUN("fma", md(fma(a, b, pick(i + NS * NS, 0)))); RUN("fmaf", mf(fmaf(fa, fb, (float)pick(i + NS * NS, 0))));
  { int bad = 0; s = 3; for (int i = 0; i < 100000; i++) { union { uint64_t u; double d; } x = { rn() }, y = { rn() }; x.u = (x.u & 0x800fffffffffffffull) | 0x3ff0000000000000ull; y.u = (y.u & 0x800fffffffffffffull) | 0x3ff0000000000000ull;
      double p = x.d * y.d, e = fma(x.d, y.d, -p), c = x.d * 134217729.0, xh = c - (c - x.d), xl = x.d - xh, d = y.d * 134217729.0, yh = d - (d - y.d), yl = y.d - yh;
      bad += e != ((xh * yh - p) + xh * yl + xl * yh) + xl * yl; } printf("fma exact product wrong %d\n", bad); }
  { long double e = fmal(1 + LDBL_EPSILON, 1 - LDBL_EPSILON, -1); printf("fmal once %d\n", e == -LDBL_EPSILON * LDBL_EPSILON);
    printf("fmal range %d %d\n", fmal(LDBL_MAX, 2, -LDBL_MAX) == LDBL_MAX, fmal(LDBL_MIN, LDBL_MIN, 0) == 0); }
  RUN("frexp", int e = 77; double m = frexp(a, &e); md(m); if (isfinite(a)) mix(e)); RUN("frexpf", int e = 77; float m = frexpf(fa, &e); mf(m); if (isfinite(fa)) mix(e)); RUN("frexpl", int e = 77; long double m = frexpl(la, &e); ml(m); if (isfinite(la)) mix(e));
  RUN("ldexp", md(ldexp(a, (int)(rn() % 4400) - 2200))); RUN("ldexpf", mf(ldexpf(fa, (int)(rn() % 600) - 300))); RUN("ldexpl", int e = (int)(rn() % 400) - 200; ml(ldexpl(la, e)));
  RUN("scalbn", md(scalbn(a, (int)(rn() % 4400) - 2200))); RUN("scalbnf", mf(scalbnf(fa, (int)(rn() % 600) - 300))); RUN("scalbnl", ml(scalbnl(la, (int)(rn() % 400) - 200)));
  RUN("scalbln", md(scalbln(a, (long)(rn() % 4400) - 2200))); RUN("scalblnf", mf(scalblnf(fa, (long)(rn() % 600) - 300))); RUN("scalblnl", ml(scalblnl(la, (long)(rn() % 400) - 200)));
  RUN("scalb", md(scalb(a, (double)((int)(rn() % 100) - 50)))); RUN("scalbf", mf(scalbf(fa, (float)((int)(rn() % 100) - 50))));
  printf("extreme exponents %g %g %g %g %g %g\n", scalbn(1, INT_MAX), scalbn(1, INT_MIN), ldexp(-1, INT_MAX), scalbln(1, LONG_MIN), scalblnf(1, LONG_MAX), (double)scalbnl(1, INT_MIN));
  printf("scalb special %g %g %g %g\n", scalb(1, INFINITY), scalb(1, -INFINITY), scalb(0, INFINITY) != scalb(0, INFINITY) ? 1.0 : 0.0, scalb(3, NAN) != 0 ? 1.0 : 0.0);
  RUN("modf", double p; md(modf(a, &p)); md(p)); RUN("modff", float p; mf(modff(fa, &p)); mf(p)); RUN("modfl", long double p; ml(modfl(la, &p)); ml(p));
  RUN("remquo", int q = 0; double r = remquo(a, b, &q); md(r); if (!isnan(r)) mix((q < 0 ? -(-q & 7) : q & 7) + 16));
  RUN("remquof", int q = 0; float r = remquof(fa, fb, &q); mf(r); if (!isnan(r)) mix((q < 0 ? -(-q & 7) : q & 7) + 16));
  RUN("remquol", int q = 0; long double r = remquol(la, lb, &q); ml(r); if (!isnan(r)) mix((q < 0 ? -(-q & 7) : q & 7) + 16));
  RUN("drem", md(drem(a, b))); RUN("dremf", mf(dremf(fa, fb)));
  RUN("significand", md(significand(a))); RUN("significandf", mf(significandf(fa)));
  RUN("finite", mix(!!finite(a))); RUN("finitef", mix(!!finitef(fa)));
  RUN("nexttoward", md(nexttoward(a, (long double)b))); RUN("nexttowardf", mf(nexttowardf(fa, (long double)fb)));
  { long double x = 1, y = nexttowardl(x, 2), z = nextafterl(x, 0); printf("nextl %d %d %d %d\n", y == 1 + LDBL_EPSILON, z == 1 - LDBL_EPSILON / 2, nexttowardl(x, x) == x, nextafterl(0, -1) < 0);
    printf("nexttoward between %d %d\n", nexttoward(1.0, 1 + LDBL_EPSILON) == 1.0 + DBL_EPSILON, nexttowardf(1.0f, 1 + LDBL_EPSILON) == 1.0f + FLT_EPSILON); }
  /* nan(): a quiet NaN whose payload is the tag, as glibc writes it */
  { const char *t[] = { "", "1", "0x1234", "077", "123456789", "abc", "0x8000000000000", "0xfffffffffffff" };
    for (int i = 0; i < 8; i++) { double d = nan(t[i]); float f = nanf(t[i]); long double l = nanl(t[i]); uint64_t u; uint32_t w; memcpy(&u, &d, 8); memcpy(&w, &f, 4); printf("nan(\"%s\") %016llx %08x %d\n", t[i], (unsigned long long)u, w, isnan(l) != 0); } }
  /* payload and sign travel through the functions that only move bits */
  { volatile uint64_t u = 0x7ff8000000abcdefull; uint64_t r; double d; memcpy(&d, (void *)&u, 8); double x = fabs(-d); memcpy(&r, &x, 8); printf("fabs payload %016llx\n", (unsigned long long)r); x = copysign(d, -1); memcpy(&r, &x, 8); printf("copysign payload %016llx\n", (unsigned long long)r); }
  printf("ilogb special %d %d %d\n", ilogb(0) == FP_ILOGB0, ilogb(NAN) == FP_ILOGBNAN, ilogb(INFINITY) == INT_MAX);
  printf("FP_ILOGB0 %d FP_ILOGBNAN %d\n", FP_ILOGB0, FP_ILOGBNAN);
  return 0;
}
