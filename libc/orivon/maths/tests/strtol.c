// Integers from strings, a64l/l64a, abs and div families, as the manual pages say.
// covers: f:a64l f:l64a f:abs f:labs f:llabs f:imaxabs f:div f:ldiv f:lldiv f:imaxdiv f:atoi f:atol f:atoll f:strtol f:strtoll f:strtoul f:strtoull f:strtoimax f:strtoumax f:wcstoimax f:wcstoumax
// native: -m32 -msse2 -mfpmath=sse
#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
static const char *en(int e) { return !e ? "0" : e == EINVAL ? "EINVAL" : e == ERANGE ? "ERANGE" : e == EDOM ? "EDOM" : e == ENOMEM ? "ENOMEM" : e == ESRCH ? "ESRCH" : e == EILSEQ ? "EILSEQ" : e == EFAULT ? "EFAULT" : e == EIO ? "EIO" : e == ENOSYS ? "ENOSYS" : e == E2BIG ? "E2BIG" : e == ENOENT ? "ENOENT" : "other"; }

static const char *in[] = {
  "0", "-0", "+0", "1", "-1", "  \t\n\v\f\r 42", "42abc", "abc", "", "   ", "-", "+", "- 1", "+-1", "--1",
  "0x", "0X1f", "0x1F", "-0x10", "0xg", "010", "-010", "08", "00101", "0B", "1010", "zZ", "Zz9",
  "2147483647", "2147483648", "-2147483648", "-2147483649", "4294967295", "4294967296", "-4294967295", "-4294967296",
  "9223372036854775807", "9223372036854775808", "-9223372036854775808", "-9223372036854775809",
  "18446744073709551615", "18446744073709551616", "-18446744073709551615", "-18446744073709551616",
  "99999999999999999999999999999999999999", "-99999999999999999999999999999999999999",
  "000000000000000000000000000000000000012", "0x7fffffffffffffff", "0xffffffffffffffff", "0x10000000000000000",
};
#define NI (int)(sizeof in / sizeof *in)
static const int bases[] = { 0, 2, 3, 7, 8, 10, 11, 16, 17, 35, 36, 1, 37, -1, 1000 };
#define NB (int)(sizeof bases / sizeof *bases)

#define ONE(tag, fn, type, fmt) do { char *e = (char *)"unset"; errno = 0; type v = fn(s, &e, base); \
  /* POSIX allows EINVAL where nothing is read, as musl sets and glibc does not */ int er = e == s && (base == 0 || (base >= 2 && base <= 36)) ? 0 : errno; long at = (base == 0 || (base >= 2 && base <= 36)) ? (long)(e - s) : -99; \
  printf("%s[%d,%d]=" fmt " at=%ld errno=%s\n", tag, i, base, v, at, en(er)); } while (0)

int main(void) {
  for (int i = 0; i < NI; i++) {
    const char *s = in[i];
    for (int b = 0; b < NB; b++) {
      int base = bases[b];
      ONE("l", strtol, long, "%ld");
      ONE("ul", strtoul, unsigned long, "%lu");
      ONE("ll", strtoll, long long, "%lld");
      ONE("ull", strtoull, unsigned long long, "%llu");
      ONE("im", strtoimax, intmax_t, "%" PRIdMAX);
      ONE("um", strtoumax, uintmax_t, "%" PRIuMAX);
      wchar_t w[80]; size_t n = strlen(s); for (size_t k = 0; k <= n; k++) w[k] = (unsigned char)s[k];
      wchar_t *we = 0; errno = 0; intmax_t wi = wcstoimax(w, &we, base); int e1 = we == w && (base == 0 || (base >= 2 && base <= 36)) ? 0 : errno;
      long a1 = (base == 0 || (base >= 2 && base <= 36)) ? (long)(we - w) : -99;
      errno = 0; uintmax_t wu = wcstoumax(w, &we, base); int e2 = we == w && (base == 0 || (base >= 2 && base <= 36)) ? 0 : errno;
      printf("w[%d,%d]=%" PRIdMAX " at=%ld errno=%s / %" PRIuMAX " errno=%s\n", i, base, wi, a1, en(e1), wu, en(e2));
    }
    printf("ato[%d] %d %ld %lld\n", i, strlen(s) < 10 ? atoi(s) : 0, strlen(s) < 10 ? atol(s) : 0, strlen(s) < 19 ? atoll(s) : 0);
  }
  /* every digit in every base, and one past it */
  for (int base = 2; base <= 36; base++) {
    char s[4] = { 0 }; int good = 1;
    for (int d = 0; d < 36; d++) {
      s[0] = "0123456789abcdefghijklmnopqrstuvwxyz"[d]; char *e; long v = strtol(s, &e, base);
      if (d < base ? (v != d || e != s + 1) : (v != 0 || e != s)) good = 0;
      if (s[0] >= 'a') { s[0] -= 32; v = strtol(s, &e, base); if (d < base ? v != d : e != s) good = 0; }
    }
    /* the largest value written in this base reads back, one more overflows */
    char big[80]; unsigned long long m = ULLONG_MAX; int n = 0; char rev[80];
    while (m) { rev[n++] = "0123456789abcdefghijklmnopqrstuvwxyz"[m % base]; m /= base; }
    for (int k = 0; k < n; k++) big[k] = rev[n - 1 - k]; big[n] = 0;
    char *e; errno = 0; unsigned long long u = strtoull(big, &e, base);
    int full = u == ULLONG_MAX && errno == 0 && !*e;
    big[n] = '0'; big[n + 1] = 0; errno = 0; u = strtoull(big, &e, base);
    printf("base %d digits=%d max=%d over=%d\n", base, good, full, u == ULLONG_MAX && errno == ERANGE && !*e);
  }
  printf("null end %ld %lu\n", strtol("77", NULL, 10), strtoul("-1", NULL, 10));

  /* a64l and l64a: radix 64, least significant digit first, six digits, 32 bits */
  const long av[] = { 0, 1, 63, 64, 4095, 4096, 123456789, 2147483647L, -1, -2147483647L - 1, 100000, 'A' };
  for (unsigned i = 0; i < sizeof av / sizeof *av; i++) {
    char copy[16]; strcpy(copy, l64a(av[i]));
    printf("l64a(%ld)=\"%s\" back=%ld\n", av[i], copy, a64l(copy));
  }
  const char *as[] = { "", ".", "/", "0", "A", "a", "z", "zzzzz1", "zzzzzz", "zzzzzzzzz", "ab!cd", " a", "......" };
  for (unsigned i = 0; i < sizeof as / sizeof *as; i++) printf("a64l(\"%s\")=%ld\n", as[i], a64l(as[i]));

  { div_t a = div(100, 7); printf("div(100, 7) %d %d\n", a.quot, a.rem); ldiv_t b = ldiv(-1000, 33); printf("ldiv(-1000, 33) %ld %ld\n", b.quot, b.rem); }
  volatile int m = -INT_MAX; volatile long l = -LONG_MAX; volatile long long q = -LLONG_MAX; volatile intmax_t j = -INTMAX_MAX;
  printf("abs %d %d %d %ld %ld %lld %lld %jd %jd\n", abs(m), abs(0), abs(7), labs(l), labs(-5), llabs(q), llabs(5), imaxabs(j), imaxabs(-9));
  const long long nd[][2] = { {7, 2}, {-7, 2}, {7, -2}, {-7, -2}, {0, 5}, {5, 7}, {-5, 7}, {INT_MAX, -1}, {INT_MIN, 2}, {INT_MIN, INT_MAX}, {LLONG_MAX, 3}, {LLONG_MIN, 7}, {LLONG_MAX, LLONG_MIN} };
  for (unsigned i = 0; i < sizeof nd / sizeof *nd; i++) {
    long long n = nd[i][0], d = nd[i][1];
    if (n >= LONG_MIN && n <= LONG_MAX && d >= LONG_MIN && d <= LONG_MAX) { ldiv_t r = { 0 }; r = ldiv((long)n, (long)d); printf("ldiv %ld %ld\n", r.quot, r.rem); }
    if (n >= INT_MIN && n <= INT_MAX && d >= INT_MIN && d <= INT_MAX) { div_t r = { 0 }; r = div((int)n, (int)d); printf("div %d %d\n", r.quot, r.rem); }
    lldiv_t r = { 0 }; r = lldiv(n, d); printf("lldiv %lld %lld\n", r.quot, r.rem);
    imaxdiv_t s = { 0 }; s = imaxdiv(n, d); printf("imaxdiv %jd %jd\n", s.quot, s.rem);
  }
  return 0;
}
