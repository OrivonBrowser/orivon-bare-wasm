// strtod, strtof, strtold and atof on the edges of the grammar, halfway cases, ranges and errno; a million printf round trips.
// covers: f:strtod f:strtof f:strtold f:strtod_l f:strtof_l f:strtold_l f:atof
// limit: 240
// native: -m32 -msse2 -mfpmath=sse
#define _GNU_SOURCE
#include <errno.h>
#include <float.h>
#include <locale.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static const char *en(int e) { return !e ? "0" : e == EINVAL ? "EINVAL" : e == ERANGE ? "ERANGE" : e == EDOM ? "EDOM" : e == ENOMEM ? "ENOMEM" : e == ESRCH ? "ESRCH" : e == EILSEQ ? "EILSEQ" : e == EFAULT ? "EFAULT" : e == EIO ? "EIO" : e == ENOSYS ? "ENOSYS" : e == E2BIG ? "E2BIG" : e == ENOENT ? "ENOENT" : "other"; }

static uint64_t s = 1;
static uint64_t rn(void) { uint64_t z = (s += 0x9e3779b97f4a7c15ull); z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull; z = (z ^ (z >> 27)) * 0x94d049bb133111ebull; return z ^ (z >> 31); }
static uint64_t bits(double d) { uint64_t u; memcpy(&u, &d, 8); return u; }
static uint32_t bitsf(float d) { uint32_t u; memcpy(&u, &d, 4); return u; }

static const char *in[] = {
  "0", "-0", "1", "-1.5", "+.5", "5.", ".", "+", "-", "", " \t\n 3.25xyz", "1e", "1e+", "1e-x", "1e5", "1E-5", "1.5e+10",
  "inf", "-INF", "Infinity", "-infinityx", "infin", "nan", "-NaN", "nan(", "nan()", "nan(12)", "nan(abc_1)", "nan(0x7)", "nan( )",
  "0x", "0x.", "0x.8", "0x1", "0X1.8P1", "0x1p", "0x1p+", "0x1.fffffffffffffp1023", "0x1.fffffffffffff8p1023", "0x1.fffffffffffff7ffp1023",
  "0x1p1024", "-0x1p1024", "0x1p-1074", "0x1p-1075", "0x1.0000000000001p-1075", "0x1p-1076", "0x1p-1022", "0x0.fffffffffffffp-1022",
  "0x1.00000000000008p0", "0x1.00000000000018p0", "0x1.000000000000080000000000000001p0", "0x10000000000000000000000000.1p-100",
  "1e308", "1.7976931348623157e308", "1.7976931348623158e308", "1.7976931348623159e308", "1e309", "-1e309", "1e400000000000000000000", "1e-400000000000000000000", "0e999999999999",
  "4.9e-324", "2.4703282292062327e-324", "2.4703282292062328e-324", "2.5e-324", "1e-400", "2.2250738585072011e-308", "2.2250738585072014e-308",
  "9007199254740993", "9007199254740993.0000000000000000000000000000000000001", "1.00000000000000011102230246251565404236316680908203125",
  "1.00000000000000011102230246251565404236316680908203124", "1.00000000000000011102230246251565404236316680908203126",
  "3.4028234663852886e38", "3.4028235677973366e38", "1.4e-45", "7e-46", "1.0000000596046447753906250000001", "16777217",
  "100000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000e-80",
  "0.000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000001e90",
};

int main(void) {
  locale_t c = newlocale(LC_ALL_MASK, "C", (locale_t)0);
  for (unsigned i = 0; i < sizeof in / sizeof *in; i++) {
    const char *t = in[i]; char *e;
    errno = 0; double d = strtod(t, &e); long nd = e - t; int ed = nd ? errno : 0;
    errno = 0; float f = strtof(t, &e); long nf = e - t; int ef = nf ? errno : 0;
    errno = 0; long double l = strtold(t, &e); long nl = e - t; int el = nl ? errno : 0;
    double a = atof(t);
    char *e1, *e2, *e3; errno = 0; double d2 = strtod_l(t, &e1, c); float f2 = strtof_l(t, &e2, c); long double l2 = strtold_l(t, &e3, c);
    int same_l = (isnan(d) ? isnan(d2) && isnan(f2) && isnan(l2) : d == d2 && f == f2 && l == l2) && e1 - t == nd && e2 - t == nf && e3 - t == nl;
    printf("%u d=%016llx at=%ld errno=%s f=%08x at=%ld errno=%s ato=%d locale=%d ", i, (unsigned long long)(isnan(d) ? (signbit(d) ? 2 : 1) : bits(d)), nd, en(ed),
           isnan(f) ? (signbit(f) ? 2u : 1u) : bitsf(f), nf, en(ef), isnan(d) ? isnan(a) : bits(a) == bits(d), same_l);
    /* long double has another format on each machine: print what both must agree on */
    /* one input is between two long doubles of x87, which then rounds twice */
    printf("ld=%.17g at=%ld range=%d\n", isnan(l) || strstr(t, "7ffp") ? 0.0 : (double)l, nl, el == ERANGE && (isinf(l) || l == 0));
  }
  /* a million doubles and floats printed and read back */
  int bad_g = 0, bad_a = 0, bad_f = 0, bad_fa = 0, bad_l = 0, bad_la = 0, bad_fixed = 0; char buf[1200];
  for (int i = 0; i < 1000000; i++) {
    union { uint64_t u; double d; } v = { rn() };
    if (i % 7 == 0) v.u &= 0x800fffffffffffffull; /* denormals */
    if (!isfinite(v.d)) continue;
    snprintf(buf, sizeof buf, "%.17g", v.d); if (bits(strtod(buf, 0)) != v.u) bad_g++;
    snprintf(buf, sizeof buf, "%a", v.d); if (bits(strtod(buf, 0)) != v.u) bad_a++;
    union { uint32_t u; float f; } w = { (uint32_t)rn() };
    if (isfinite(w.f)) {
      snprintf(buf, sizeof buf, "%.9g", w.f); if (bitsf(strtof(buf, 0)) != w.u) bad_f++;
      snprintf(buf, sizeof buf, "%a", w.f); if (bitsf(strtof(buf, 0)) != w.u) bad_fa++;
    }
    if (i % 10 == 0) {
      long double q = (long double)v.d / 3.0L * (1 + (long double)(rn() % 1000) * LDBL_EPSILON);
      snprintf(buf, sizeof buf, "%.*Lg", LDBL_DECIMAL_DIG, q); if (strtold(buf, 0) != q) bad_l++;
      snprintf(buf, sizeof buf, "%La", q); if (strtold(buf, 0) != q) bad_la++;
    }
    if (i % 1000 == 0) { snprintf(buf, sizeof buf, "%.1100f", v.d); if (bits(strtod(buf, 0)) != v.u) bad_fixed++; }
  }
  printf("round trips wrong: g %d a %d float %d floata %d long %d longa %d fixed %d\n", bad_g, bad_a, bad_f, bad_fa, bad_l, bad_la, bad_fixed);
  /* what printf writes is itself the same as on Linux */
  s = 7; uint64_t h = 1469598103934665603ull;
  const char *fm[] = { "%g", "%.17g", "%e", "%.0e", "%f", "%.3f", "%#g", "%+.10g", "% 020.6f", "%-30.20e|", "%.40g", "%.0f", "%#.0f", "%G", "%E", "%F", "%.1a", "%a" };
  for (int i = 0; i < 100000; i++) {
    union { uint64_t u; double d; } v = { rn() }; double x = v.d;
    if (i % 2) x = (double)(int64_t)(rn() % 2000001 - 1000000) / (double)(1 << (rn() % 12));
    int k = i % (int)(sizeof fm / sizeof *fm);
    if (isnan(x)) x = NAN;
    if (k >= 16 && x != 0 && fabs(x) < DBL_MIN) x = 1.0 / 3; /* how a denormal is normalised in %a is the library's choice */
    snprintf(buf, sizeof buf, fm[k], x);
    for (char *p = buf; *p; p++) h = (h ^ (unsigned char)*p) * 1099511628211ull;
  }
  printf("printf hash %016llx\n", (unsigned long long)h);
  printf("%g %g %g %.3f %a %a %a %a\n", INFINITY, -INFINITY, NAN, 2.5, 1.0, 0.0, -0.5, 1.5f);
  /* very long input */
  char *big = malloc(200010); memset(big, '1', 200000); strcpy(big + 200000, "e-199999");
  char *e; errno = 0; double d = strtod(big, &e); printf("long %.17g %d errno=%s\n", d, *e == 0, en(errno));
  memset(big, '0', 200000); big[1] = '.'; strcpy(big + 200000, "1e199999"); d = strtod(big, &e); printf("zeros %.17g %d\n", d, *e == 0);
  big[0] = '0'; big[1] = 'x'; memset(big + 2, '0', 1000); strcpy(big + 1002, "1p4"); d = strtod(big, &e); printf("hexzeros %g %d\n", d, *e == 0);
  return 0;
}
