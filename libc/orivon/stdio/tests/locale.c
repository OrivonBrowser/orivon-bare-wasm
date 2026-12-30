// A UTF-8 locale, and Latin-1 to UTF-8 with iconv.
// covers: b:61 b:62
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <errno.h>
#include <iconv.h>
#include <langinfo.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>
#include <unistd.h>
int main(void) {
  printf("start %s %zu\n", setlocale(LC_ALL, NULL), MB_CUR_MAX);
  printf("set %d\n", !!setlocale(LC_ALL, "C.UTF-8")); printf("%s %d %s\n", setlocale(LC_CTYPE, NULL), MB_CUR_MAX >= 4, nl_langinfo(CODESET));
  wchar_t w[64]; char b[64]; size_t n = mbstowcs(w, "h\xc3\xa9\xe2\x82\xac\xf0\x9f\x98\x80\xe6\x97\xa5", 64);
  printf("mbstowcs %zu %x %x %x %x\n", n, (unsigned)w[1], (unsigned)w[2], (unsigned)w[3], (unsigned)w[4]);
  printf("back %zu\n", wcstombs(b, w, 64)); printf("%s\n", b);
  printf("widths %d %d %d %d %d\n", wcwidth(L'a'), wcwidth(0xe9), wcwidth(0x65e5), wcwidth(0x301), wcwidth(7));
  printf("case %x %x %x %d %d %d %d\n", (unsigned)towupper(0xe9), (unsigned)towlower(0x394), (unsigned)towupper(0x44f), !!iswalpha(0x65e5), !!iswupper(0xc9), !!iswspace(0x3000), !!iswdigit('7'));
  errno = 0; int k = (int)mbstowcs(w, "\xff\xfe", 64); printf("bad %d %d\n", k, errno == EILSEQ);
  errno = 0; printf("surrogate %d\n", (int)mbrtowc(w, "\xed\xa0\x80", 3, NULL)); errno = 0; printf("overlong %d\n", (int)mbrtowc(w, "\xc0\x80", 2, NULL));
  { mbstate_t st = {0}; const char *s = "\xe2\x82\xac"; int a = (int)mbrtowc(w, s, 1, &st), c = (int)mbrtowc(w, s + 1, 1, &st), d = (int)mbrtowc(w, s + 2, 1, &st); printf("split %d %d %d %x\n", a, c, d, (unsigned)w[0]); }
  { FILE *f = tmpfile(); k = fwprintf(f, L"%ls %s|", L"\u00e9\u20ac", "\xc3\xa9"); printf("wide %d", k); fflush(f); long len = lseek(fileno(f), 0, SEEK_CUR); printf(" %ld\n", len); fclose(f); }
  iconv_t cd = iconv_open("UTF-8", "ISO-8859-1"); printf("open %d\n", cd != (iconv_t)-1);
  { unsigned char in[256], out[600]; for (int i = 0; i < 256; i++) in[i] = i; char *ip = (char *)in, *op = (char *)out; size_t il = 256, ol = sizeof out; size_t r = iconv(cd, &ip, &il, &op, &ol); unsigned long h = 0; for (int i = 0; i < (int)(sizeof out - ol); i++) h = h * 31 + out[i]; printf("all %zu %zu %zu %lx\n", r, il, sizeof out - ol, h & 0xffffffff); }
  { char in[] = "caf\xe9!", out[16] = {0}; char *ip = in, *op = out; size_t il = 5, ol = 4; errno = 0; size_t r = iconv(cd, &ip, &il, &op, &ol); printf("e2big %d %d %zu %zu\n", (int)r, errno == E2BIG, il, ol); ol = 10; r = iconv(cd, &ip, &il, &op, &ol); printf("rest %zu %s %zu\n", r, out, il); printf("flush %zu\n", iconv(cd, NULL, NULL, &op, &ol)); }
  printf("close %d\n", iconv_close(cd));
  cd = iconv_open("ISO-8859-1", "UTF-8"); { char in[] = "\xc3\xa9", out[8] = {0}; char *ip = in, *op = out; size_t ol = 8; size_t il; size_t r; printf("back %d\n", (int)iconv(cd, &ip, &(size_t){2}, &op, &ol)); ip = "\xc3"; il = 1; errno = 0; r = iconv(cd, &ip, &il, &op, &ol); printf("partial %d %d\n", (int)r, errno == EINVAL); } iconv_close(cd);
  { const char *names[] = {"latin1", "LATIN1", "iso88591", "ISO_8859-1", "utf8", "UTF-8//TRANSLIT", "UTF-8//IGNORE"}; for (int i = 0; i < 7; i++) { iconv_t c = iconv_open("UTF-8", names[i]); printf("%s %d\n", names[i], c != (iconv_t)-1); if (c != (iconv_t)-1) iconv_close(c); } }
  errno = 0; int u = iconv_open("no-such", "UTF-8") == (iconv_t)-1; printf("unknown %d %d\n", u, errno == EINVAL);
  return 0;
}
