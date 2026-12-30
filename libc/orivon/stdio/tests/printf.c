// printf conversions against glibc: each group prints a hash of its lines; "-v" as an argument prints them all.
// covers: f:printf f:snprintf f:sprintf
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <errno.h>
#include <float.h>
#include <limits.h>
#include <locale.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static int verbose; static unsigned long long h; static int n;
static void line(const char *fmt, const char *s, int r) {
  char t[4600]; int l = snprintf(t, sizeof t, "[%s] <%s> %d", fmt, s, r);
  for (int i = 0; i < l && t[i]; i++) h = (h ^ (unsigned char)t[i]) * 1099511628211ULL;
  n++; if (verbose) puts(t);
}
static void begin(void) { h = 1469598103934665603ULL; n = 0; }
static void end(const char *g) { printf("%s: %d cases %016llx\n", g, n, h); }
#define ONE(f, ...) do { char o[4200]; int r = snprintf(o, sizeof o, f, __VA_ARGS__); line(f, o, r); } while (0)
static const char *W[] = {"", "1", "2", "8", "24", "*"};
static const char *P[] = {"", ".", ".0", ".1", ".3", ".8", ".17", ".25", ".*"};
static void build(char *f, int flags, const char *w, const char *p, const char *len, char c) {
  char *q = f; *q++ = '%';
  for (int i = 0; i < 5; i++) if (flags >> i & 1) *q++ = "-+ #0"[i];
  sprintf(q, "%s%s%s%c", w, p, len, c);
}
#define RUN(f, w, p, v) do { char o[4200]; int r; \
  if (*w == '*' && !strcmp(p, ".*")) { r = snprintf(o, sizeof o, f, st, pr, v); } \
  else if (*w == '*') r = snprintf(o, sizeof o, f, st, v); \
  else if (!strcmp(p, ".*")) r = snprintf(o, sizeof o, f, pr, v); \
  else r = snprintf(o, sizeof o, f, v); line(f, o, r); } while (0)
#define SWEEP(c, len, type, vals) do { for (unsigned k = 0; k < sizeof vals / sizeof *vals; k++) { char g[64]; begin(); \
  for (int fl = 0; fl < 32; fl++) for (int i = 0; i < 6; i++) for (int j = 0; j < 9; j++) for (int s = 0; s < 2; s++) { \
    if (s && *W[i] != '*' && strcmp(P[j], ".*")) continue; int st = s ? -13 : 11, pr = s ? -2 : 6; \
    char f[40]; build(f, fl, W[i], P[j], len, c); RUN(f, W[i], P[j], (type)vals[k]); } \
  snprintf(g, sizeof g, "%%%s%c #%u", len, c, k); end(g); } } while (0)

int main(int argc, char **argv) {
  verbose = argc > 1;
  static const int iv[] = {0, 1, -1, 42, INT_MAX, INT_MIN, 0x80, 0x8000};
  static const long long llv[] = {0, -1, LLONG_MAX, LLONG_MIN, 1234567890123LL};
  static const double dv[] = {0.0, -0.0, 1.0, -1.5, 0.5, 2.5, 3.5, 0.125, 0.375, 1.005, 9.995, 99.9999999, 100.0, 1e-4, 1e-5, 123456.0, 1234567.0,
    1e15, 1e16, 1e21, 1e22, 1e23, 1e100, 1.7976931348623157e308, 4.9406564584124654e-324, 2.2250738585072014e-308, 0.1, 1.0 / 3, 9.5, 0.95, 1e300 * 10};
  static const double av[] = {0.0, -0.0, 1.0, -1.5, 0.5, 2.5, 3.5, 0.125, 1.005, 100.0, 1e-5, 1e23, 1.7976931348623157e308, 2.2250738585072014e-308, 0.1, 1.0 / 3, 9.5, 0.95};
  static const char *sv[] = {"", "a", "hello", "h\xc3\xa9llo"};
  SWEEP('d', "", int, iv); SWEEP('i', "", int, iv); SWEEP('u', "", unsigned, iv); SWEEP('o', "", unsigned, iv); SWEEP('x', "", unsigned, iv); SWEEP('X', "", unsigned, iv); SWEEP('b', "", unsigned, iv);
  SWEEP('d', "hh", int, iv); SWEEP('x', "hh", int, iv); SWEEP('d', "h", int, iv); SWEEP('u', "h", int, iv);
  SWEEP('d', "ll", long long, llv); SWEEP('u', "ll", unsigned long long, llv); SWEEP('x', "ll", unsigned long long, llv); SWEEP('o', "j", uintmax_t, llv); SWEEP('d', "j", intmax_t, llv);
  SWEEP('f', "", double, dv); SWEEP('e', "", double, dv); SWEEP('g', "", double, dv); SWEEP('a', "", double, av);
  SWEEP('F', "", double, dv); SWEEP('E', "", double, dv); SWEEP('G', "", double, dv); SWEEP('A', "", double, av);
  double nv[] = {INFINITY, -INFINITY, NAN, -NAN};
  SWEEP('f', "", double, nv); SWEEP('G', "", double, nv); SWEEP('a', "", double, nv);
  SWEEP('s', "", const char *, sv); SWEEP('c', "", int, iv);
  /* Long double values that both an 80-bit and a 128-bit format hold exactly. */
  static const long double lv[] = {0.0L, -1.0L, 2.5L, 0.125L, 123456789.125L, 18446744073709551615.0L, 0x1p-70L, 0x1p200L, 0x1p-1000L};
  SWEEP('f', "L", long double, lv); SWEEP('e', "L", long double, lv); SWEEP('g', "L", long double, lv);

  begin();
  ONE("%8s|", (char *)0); ONE("%p|", (void *)0x1234); ONE("%-10p|", (void *)16);
  ONE("%zu %zd %td", (size_t)12345, (ssize_t)-5, (ptrdiff_t)-7); ONE("%%|%5c|%-5c|", 'a', 'b'); ONE("%c%c%c", 'a', 0, 'b');
  ONE("%.4s|", "ab"); ONE("%10.2s|%-10.2s|", "abc", "xyz"); ONE("%-*d|%*d|%.*d|", 6, 1, -6, 2, -1, 0); ONE("%.0d|%.0x|%#.0o|%#x|%#o|", 0, 0u, 0u, 0u, 0u);
  ONE("%'d %'f", 1234567, 1234567.5); ONE("%+05d|% 05d|%-05d|", 3, 3, 3); ONE("%#010x|%#-10X|", 255u, 255u); ONE("%lc|%5lc|", (wint_t)'A', (wint_t)'B');
  ONE("%ls|%.2ls|%6ls|", L"wide", L"wide", L"ab"); ONE("%C%S", (wint_t)'z', L"yz"); ONE("%hhd %hhu %hd %hu", 511, -1, 70000, -1);
  errno = ENOENT; ONE("%m|%d", 7); errno = EACCES; ONE("%20m|%d", 7); errno = EPERM; ONE("%.3m|%d", 7); errno = 0; ONE("%m|%d", 7);
  ONE("%2$s %1$s", "a", "b"); ONE("%1$d %1$x %1$o", 64); ONE("%2$*1$d|", 8, 42); ONE("%3$.*2$f|%1$s", "s", 3, 3.14159); ONE("%2$-*1$s|", 7, "ab");
  ONE("%1$lld %2$Lf %3$d %4$f", 1LL << 40, 2.5L, 3, 4.5);
  end("odd");
  begin(); int a = -1; long long b = -1; short c = -1; signed char d = -1; size_t e = 9; long f = -1;
  ONE("ab%n|%d", &a, 1); ONE("%lld%lln", 123456LL, &b); ONE("xyz%hn%d", &c, 2); ONE("%5d%hhn", 1, &d); ONE("%s%zn", "four", &e); ONE("%10s%ln", "", &f);
  printf("n: %d %lld %d %d %zu %ld\n", a, b, c, d, e, f); end("count");
  char x[8]; memset(x, 'z', sizeof x); int r = snprintf(x, 0, "hello"); printf("zero %d %c\n", r, x[0]);
  r = snprintf(NULL, 0, "%100d", 1); printf("null %d\n", r);
  r = snprintf(x, 1, "hello"); printf("one %d %zu\n", r, strlen(x));
  r = snprintf(x, 4, "hello"); printf("four %d %s %c\n", r, x, x[4]);
  r = snprintf(x, 6, "hello"); printf("exact %d %s\n", r, x);
  errno = 0; r = snprintf(NULL, 0, "%2147483647d%2147483647d", 1, 1); printf("overflow %d %d\n", r, errno == EOVERFLOW);
  errno = 0; r = snprintf(NULL, 0, "x%2147483647d", 1); printf("overflow1 %d %d\n", r, errno == EOVERFLOW);
  r = sprintf(x, "%s-%d", "ab", 12); printf("sprintf %d %s\n", r, x);
  r = printf("printf %d %s %.2f\n", -3, "s", 1.5); printf("returned %d\n", r);
  { char big[3000]; r = snprintf(big, sizeof big, "%.1100f", 0x1p-1074); printf("denormal %d %s\n", r, big + r - 30); }
  { char big[8000]; r = snprintf(big, sizeof big, "%.0Lf", 0x1p1000L); printf("bigL %d %.40s\n", r, big); }
  { char a1[80]; long double q = 1.0L / 3; snprintf(a1, sizeof a1, "%La", q); printf("La roundtrip %d\n", strtold(a1, NULL) == q);
    snprintf(a1, sizeof a1, "%.40Lg", q); printf("Lg roundtrip %d %.18s\n", strtold(a1, NULL) == q, a1); }
  setlocale(LC_ALL, "C.UTF-8");
  begin(); ONE("%ls|%lc|", L"h\u00e9\u20ac", (wint_t)0x1F600); ONE("%.3ls|%.4ls|", L"h\u00e9\u20ac", L"h\u00e9\u20ac"); ONE("%8ls|", L"\u20ac"); ONE("%5s|", "\xc3\xa9"); end("utf8");
  errno = 0; setlocale(LC_ALL, "C"); r = snprintf(x, sizeof x, "%lc", (wint_t)0x20AC); printf("C locale euro %d %d\n", r, errno == EILSEQ);
  return 0;
}
