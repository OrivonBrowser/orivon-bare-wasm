// The multibyte calls of stdlib in the C locale and in UTF-8.
// covers: f:mblen f:mbtowc f:wctomb f:mbstowcs f:wcstombs
#include <errno.h>
#include <limits.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
static const char *en(int e) { return !e ? "0" : e == EINVAL ? "EINVAL" : e == ERANGE ? "ERANGE" : e == EDOM ? "EDOM" : e == ENOMEM ? "ENOMEM" : e == ESRCH ? "ESRCH" : e == EILSEQ ? "EILSEQ" : e == EFAULT ? "EFAULT" : e == EIO ? "EIO" : e == ENOSYS ? "ENOSYS" : e == E2BIG ? "E2BIG" : e == ENOENT ? "ENOENT" : "other"; }
static void run(const char *loc) {
  int set = setlocale(LC_ALL, loc) != 0;
  printf("== %s %d max=%zu\n", loc, set, MB_CUR_MAX >= 4 ? (size_t)4 : (size_t)MB_CUR_MAX);
  const char *s[] = { "", "a", "\x7f", "\xc3\xa9", "\xe2\x82\xac", "\xf0\x9f\x98\x80", "\xc3", "\xe2\x82", "\x80", "\xc0\xaf", "\xed\xa0\x80", "\xff", "\xf4\x8f\xbf\xbf" };
  /* in the C locale glibc refuses bytes above 127 and musl takes each as a character of its own: only ASCII is compared there */
  for (int i = 0; i < (strcmp(loc, "C") ? 13 : 3); i++) {
    size_t n = strlen(s[i]); wchar_t w = 9999;
    /* with no byte to read, glibc and musl differ in errno, and for "" in the value: only that nothing is read is kept */
    { wchar_t none = 9999; printf("%d/0: %d\n", i, mbtowc(&none, s[i], 0) <= 0); mbtowc(0, 0, 0); }
    for (size_t lim = 1; lim <= n + 1; lim++) {
      errno = 0; int a = mbtowc(&w, s[i], lim); int ea = a < 0 && lim > n ? errno : 0; /* glibc sets no errno for a character cut short */ mbtowc(0, 0, 0);
      errno = 0; int b = mblen(s[i], lim); mblen(0, 0);
      printf("%d/%zu: %d %x %s len=%d\n", i, lim, a, a >= 0 ? (unsigned)w : 0u, en(ea), b);
    }
    wchar_t out[8] = { 0 }; errno = 0; size_t k = mbstowcs(out, s[i], 8); printf(" mbs %zd %lx %s count=%zd\n", (ssize_t)k, (long)out[0], en(k == (size_t)-1 ? errno : 0), (ssize_t)mbstowcs(0, s[i], 0));
  }
  printf("state %d %d %d\n", mbtowc(0, 0, 0), mblen(0, 0), wctomb(0, 0));
  const long wc[] = { 0, 'a', 0x7f, 0x80, 0xe9, 0xff, 0x100, 0x7ff, 0x800, 0x20ac, 0xd800, 0xdfff, 0xfffd, 0xffff, 0x10000, 0x10ffff, -1 };
  for (int i = 0; i < 17; i++) {
    if (!strcmp(loc, "C") && wc[i] >= 0xd800 && wc[i] <= 0xdfff) continue; /* musl's C locale writes those back as the bytes they stand for */
    char m[MB_LEN_MAX + 4] = { 0 }; errno = 0; int k = wctomb(m, wc[i]); printf("wctomb %x: %d errno=%s", (unsigned)wc[i], k, en(k < 0 ? errno : 0)); for (int j = 0; j < k; j++) printf(" %02x", (unsigned char)m[j]);
    wchar_t w[2] = { wc[i], 0 }; char o[16] = { 0 }; errno = 0; size_t q = wcstombs(o, w, sizeof o); printf(" | %zd %s\n", (ssize_t)q, en(q == (size_t)-1 ? errno : 0));
  }
  wchar_t w[] = L"a\u00e9\u20acz"; if (loc[0] == 'C' && !loc[1]) wcscpy(w, L"abcz");
  for (int n = 0; n <= 10; n++) { char o[16]; memset(o, '#', sizeof o); o[15] = 0; size_t k = wcstombs(o, w, n); int used = 0; while (used < 15 && o[used] != '#') used++; printf("wcstombs %d: %zd used=%d term=%d\n", n, (ssize_t)k, used, memchr(o, 0, 15) != 0); }
  for (int n = 0; n <= 6; n++) { wchar_t o[8] = { 1, 1, 1, 1, 1, 1, 1, 1 }; size_t k = mbstowcs(o, loc[0] == 'C' && !loc[1] ? "abcz" : "a\xc3\xa9\xe2\x82\xacz", n); printf("mbstowcs %d: %zd %d\n", n, (ssize_t)k, (int)o[k < 7 ? k : 7]); }
  printf("size %zd\n", (ssize_t)wcstombs(0, w, 0));
}
int main(void) { run("C"); run("C.UTF-8"); return 0; }
