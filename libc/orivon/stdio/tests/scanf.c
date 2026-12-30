// scanf conversions against glibc.
// covers: f:sscanf f:vsscanf f:scanf f:vscanf f:fscanf f:vfscanf
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <errno.h>
#include <locale.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static const char *nums[] = {"", " ", "0", "1", "-1", "+1", "  42x", "007", "08", "0x1f", "0X1F", "+0", "-", "+", "--1", "+-1", "123456789", "2147483647", "-2147483648", "\t\n 9", "1_000", "1,000", "x1"};
static const char *flts[] = {"", "0", "1.5", "-1.5e3", ".5", "5.", ".", "-.e1", "inf", "-INF", "infinity", "infinit", "infx", "nan", "0x1.8p1", "0x", "1e500", "  +2.5z", "e5", "in", "na", "1..2", "3.4028236e38"};
static void ints(const char *in) {
  static const char *f[] = {"%d%n", "%i%n", "%o%n", "%x%n", "%X%n", "%u%n", "%3d%n", "%1i%n", "%3i%n"};
  printf("[%s]", in);
  for (unsigned i = 0; i < sizeof f / sizeof *f; i++) { int v = -77, c = -1; int r = sscanf(in, f[i], &v, &c); printf(" %d:%d:%d", r, v, c); }
  putchar('\n');
}
static void floats(const char *in) {
  float f = -7; double d = -7; long double l = -7; int c = -1, c2 = -1, c3 = -1, c4 = -1; double w = -7;
  int r1 = sscanf(in, "%f%n", &f, &c), r2 = sscanf(in, "%lf%n", &d, &c2), r3 = sscanf(in, "%Lg%n", &l, &c3), r4 = sscanf(in, "%3le%n", &w, &c4);
  printf("[%s] %d:%a:%d %d:%a:%d %d:%g:%d %d:%g:%d\n", in, r1, f, c, r2, d, c2, r3, (double)l, c3, r4, w, c4);
}
static int via_v(const char *in, const char *fmt, ...) { va_list a; va_start(a, fmt); int r = vsscanf(in, fmt, a); va_end(a); return r; }
static int via_vf(FILE *s, const char *fmt, ...) { va_list a; va_start(a, fmt); int r = vfscanf(s, fmt, a); va_end(a); return r; }
static int via_vs(const char *fmt, ...) { va_list a; va_start(a, fmt); int r = vscanf(fmt, a); va_end(a); return r; }
#define S(in, fmt, ...) do { memset(s, '#', sizeof s - 1); s[sizeof s - 1] = 0; memset(t, '#', sizeof t - 1); t[sizeof t - 1] = 0; c = -1; a = b = -1; \
  int r = sscanf(in, fmt, __VA_ARGS__); printf("[%s|%s] %d s=%.12s t=%.12s a=%d b=%d n=%d\n", in, fmt, r, s, t, a, b, c); } while (0)
int main(void) {
  char s[64], t[64]; int a, b, c;
  for (unsigned i = 0; i < sizeof nums / sizeof *nums; i++) ints(nums[i]);
  for (unsigned i = 0; i < sizeof flts / sizeof *flts; i++) floats(flts[i]);
  S("hello world", "%s %s%n", s, t, &c); S("hello", "%3s%s%n", s, t, &c); S("   ", "%s%n", s, &c); S("", "%s%n", s, &c); S("a", "%s %d%n", s, &a, &c);
  S("abc", "%c%n", s, &c); S("abc", "%2c%n", s, &c); S(" x", "%c%n", s, &c); S(" x", " %c%n", s, &c);
  S("abc123", "%[a-z]%[0-9]%n", s, t, &c); S("]-^x", "%[]^-]%n", s, &c); S("abc]d", "%[^]]%n", s, &c); S("a-b", "%[a-]%n", s, &c); S("zyx", "%[z-a]%n", s, &c);
  S("123", "%[^0-9]%n", s, &c); S("aaaa", "%2[a]%[a]%n", s, t, &c); S("", "%[a]%n", s, &c); S("  a", "%[a ]%n", s, &c);
  S("12 34", "%*d %d%n", &a, &c); S("12 34", "%d%*c%d%n", &a, &b, &c); S("50%x", "%d%%%s%n", &a, s, &c); S("5 %x", "%d%%%s%n", &a, s, &c);
  S("key=val;", "key=%[^;];%n", s, &c); S("kex=1", "key=%d%n", &a, &c); S("k", "key%n", &c); S("", "abc%n", &c); S("abc", "abc%d%n", &a, &c);
  S("  7", "%n%d", &c, &a); S("12ab", "%d%d%n", &a, &b, &c); S("-", "%d%s%n", &a, s, &c); S("12", "%2$d%1$d", &a, &b); S("1 2", "%2$d %1$d", &a, &b);
  { long long ll = 0; unsigned long long u = 0; intmax_t j = 0; size_t z = 0; ptrdiff_t p = 0; short h = 0; signed char hh = 0; long l = 0; void *v = 0;
    int r = sscanf("-9223372036854775808 18446744073709551615 -5 6 -7 -30000 -100 123456", "%lld %llu %jd %zu %td %hd %hhd %ld", &ll, &u, &j, &z, &p, &h, &hh, &l);
    printf("%d %lld %llu %jd %zu %td %d %d %ld\n", r, ll, u, j, z, p, h, hh, l);
    r = sscanf("0x1234", "%p", &v); printf("p %d %lx\n", r, (unsigned long)v);
    r = sscanf("-1", "%llu", &u); printf("neg %d %llu\n", r, u); }
  { char *m = 0, *n = 0, *o = 0; int r = sscanf("alpha 123 xy", "%ms %m[0-9] %mc", &m, &n, &o); printf("m %d %s %s %c\n", r, m, n, *o); free(m); free(n); free(o);
    static char big[200000]; memset(big, 'q', sizeof big - 1); m = 0; r = sscanf(big, "%ms", &m); printf("mbig %d %zu\n", r, strlen(m)); free(m);
    int d = 0; r = sscanf(big, "%*s%n", &d); printf("big %d %d\n", r, d); }
  setlocale(LC_ALL, "C.UTF-8");
  { wchar_t w[16] = {0}, x[16] = {0}; int r = sscanf("h\xc3\xa9\xe2\x82\xac ab\xc3\xa9z", "%ls %l[^z]%n", w, x, &c); printf("wide %d %zu %x %zu %d\n", r, wcslen(w), (unsigned)w[2], wcslen(x), c);
    r = sscanf("\xc3\xa9\xc3\xa8x", "%2s%n", s, &c); printf("bytes %d %zu %d\n", r, strlen(s), c); }
  printf("v %d\n", via_v("3 4", "%d %d", &a, &b)); printf("%d %d\n", a, b);
  FILE *f = tmpfile(); fputs("10 7 20 100 tail\nnext", f); rewind(f);
  { int r = fscanf(f, "%d", &a); printf("f %d %d %ld\n", r, a, ftell(f)); r = fscanf(f, "%i", &a); printf("f %d %d %ld\n", r, a, ftell(f));
    r = fscanf(f, "%s", s); printf("f %d %s\n", r, s); double d = 0; r = fscanf(f, "%lf", &d); printf("f %d %g %ld\n", r, d, ftell(f));
    r = via_vf(f, "%s", s); printf("vf %d %s\n", r, s); r = fscanf(f, "%*[^\n]"); printf("skip %d %c\n", r, fgetc(f)); r = fscanf(f, "%s%n", s, &c); printf("last %d %s %d eof %d\n", r, s, c, !!feof(f));
    r = fscanf(f, "%s", s); printf("eof %d %d\n", r, !!feof(f)); }
  if (!freopen("scanf.in", "w", stdin)) return 1;
  f = fopen("scanf.in", "w"); fputs("5 six 7 8\n", f); fclose(f);
  if (!freopen("scanf.in", "r", stdin)) return 1;
  { int r = scanf("%d %s", &a, s); printf("scanf %d %d %s\n", r, a, s); r = via_vs("%d %d", &a, &b); printf("vscanf %d %d %d\n", r, a, b); r = scanf("%d", &a); printf("scanf end %d %d\n", r, !!ferror(stdin)); }
  remove("scanf.in");
  /* A read that fails is EOF with the error set. */
  f = fopen("/dev/null", "w"); errno = 0; { int r = fscanf(f, "%d", &a); printf("write stream %d %d\n", r, errno == EBADF); }
  return 0;
}
