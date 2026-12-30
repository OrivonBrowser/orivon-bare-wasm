// Cuts of what three programs do with these calls: seq's long double steps (coreutils), sort -g's order (coreutils) and awk's rand, srand and number printing.
// covers: f:strtold f:strtod f:qsort f:rand f:srand
// native: -m32 -msse2 -mfpmath=sse
#include <errno.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* seq first step last: the count of steps decides whether the last number is printed */
static void seq(const char *a, const char *s, const char *b, const char *fmt) {
  long double first = strtold(a, 0), step = strtold(s, 0), last = strtold(b, 0), x = first; int n = 0;
  for (long double i = 1; step < 0 ? x >= last : x <= last; i++) { printf(fmt, x); n++; putchar(0x20); x = first + i * step; if (n > 30) break; }
  putchar('\n');
}

/* sort -g: what is not a number first, then NaN, then by value */
static int general(const void *pa, const void *pb) {
  const char *sa = *(char *const *)pa, *sb = *(char *const *)pb; char *ea, *eb;
  long double a = strtold(sa, &ea), b = strtold(sb, &eb);
  if (sa == ea) return sb == eb ? 0 : -1;
  if (sb == eb) return 1;
  return a < b ? -1 : a > b ? 1 : a == b ? 0 : b == b ? -1 : a == a ? 1 : 0;
}

/* awk: integers print whole, others with %.6g */
static void num(double d) {
  if (d == floor(d) && fabs(d) < 9.2e18) printf("%lld ", (long long)d); else printf("%.6g ", d);
}

int main(void) {
  seq("0", "0.1", "1", "%Lg"); seq("1", ".5", "3", "%.1Lf"); seq("-2", "0.25", "-1", "%.2Lf"); seq("5", "-1.5", "0", "%Lg"); seq("0", "1e18", "3e18", "%.0Lf");
  const char *v[] = { "10", "9", "-1e400", "1e-400", "abc", "", "nan", "inf", "-inf", "0x10", " 3.5", "+2", "2.0", "2", "1e5000", "-0", "0", "1.5e2", "150", "12x" };
  int n = sizeof v / sizeof *v; qsort(v, n, sizeof *v, general); for (int i = 0; i < n; i++) printf("[%s]", v[i]); putchar('\n');
  /* awk's rand() is in [0,1); srand(seed) repeats */
  for (int seed = 0; seed < 4; seed++) { srand(seed); for (int i = 0; i < 5; i++) num(rand() / (RAND_MAX + 1.0)); putchar('\n'); }
  srand(10); for (int i = 0; i < 12; i++) num(1 + (int)(6 * (rand() / (RAND_MAX + 1.0)))); putchar('\n');
  const char *nums[] = { "1", "1.5", "0x1A", "1e3", "  -7  ", "3 apples", "inf", "+nan", ".5.", "100000000000000000000", "0.1", "123456789.123" };
  double sum = 0; for (int i = 0; i < 12; i++) { char *e; double d = strtod(nums[i], &e); num(d); if (isfinite(d)) sum += d; } putchar('\n'); num(sum); num(sum / 7); num(1.0 / 3); num(2.0 / 3 * 3); num(exp(1) ); num(log(100)); num(pow(2, 0.5)); num(atan2(1, 1) * 4); putchar('\n');
  return 0;
}
