// covers: b:61 b:62 b:63 b:64 f:tcgetattr
#include "common.h"
#include <locale.h>
#include <langinfo.h>
#include <iconv.h>
#include <termios.h>
#include <time.h>
#include <wchar.h>
int main(void) {
  printf("setlocale %d\n", setlocale(LC_ALL, "C.UTF-8") != NULL);
  printf("codeset %s, mb max at least 4 %d\n", nl_langinfo(CODESET), (int)MB_CUR_MAX >= 4);
  wchar_t w = 0; int len = mbtowc(&w, "\xc3\xa9", 2); printf("mbtowc %d %x\n", len, (int)w);
  setenv("LC_ALL", "C.UTF-8", 1); printf("from env %d %s\n", setlocale(LC_ALL, "") != NULL, nl_langinfo(CODESET));
  // every Latin-1 byte into UTF-8 and back
  iconv_t c = iconv_open("UTF-8", "ISO-8859-1"), b = iconv_open("ISO-8859-1", "UTF-8");
  printf("open %d %d\n", c != (iconv_t)-1, b != (iconv_t)-1);
  char in[256], out[600], back[256]; for (int i = 0; i < 256; i++) in[i] = i;
  char *i = in, *o = out; size_t il = 256, ol = sizeof out; size_t r = iconv(c, &i, &il, &o, &ol); printf("converted %zd, left %zu, bytes %zu\n", (ssize_t)r, il, sizeof out - ol);
  int good = 1; for (int k = 0; k < 256; k++) { unsigned char *u = (unsigned char *)out + (k < 128 ? k : 128 + 2 * (k - 128)); if (k < 128 ? u[0] != k : (u[0] != (0xc0 | k >> 6) || u[1] != (0x80 | (k & 63)))) good = 0; } printf("bytes right %d\n", good);
  char *j = out, *p = back; size_t jl = sizeof out - ol, pl = sizeof back; iconv(b, &j, &jl, &p, &pl); printf("round trip %d\n", !memcmp(in, back, 256));
  // little room
  i = in + 200; il = 3; o = out; ol = 3; errno = 0; r = iconv(c, &i, &il, &o, &ol); printf("small out: %zd %s, left in %zu out %zu\n", (ssize_t)r, en(errno), il, ol);
  iconv_close(c); iconv_close(b);
  // a pipe
  int f[2]; pipe(f); struct termios t; errno = 0; int k = tcgetattr(f[0], &t); printf("tcgetattr pipe: %d %s, isatty %d\n", k, en(k ? errno : 0), isatty(f[0]));
  R("tcgetattr closed", tcgetattr(300, &t));
  int fd = open("reg", O_CREAT | O_RDWR, 0600); k = tcgetattr(fd, &t); printf("tcgetattr file: %d %s\n", k, en(k ? errno : 0)); unlink("reg");
  // local time is UTC
  time_t when = 86400 * 200 + 3661; struct tm l = *localtime(&when), g = *gmtime(&when);
  printf("local hour %d gm hour %d, offset %ld, zone %s\n", l.tm_hour, g.tm_hour, l.tm_gmtoff, l.tm_zone);
  printf("mktime back %d\n", mktime(&l) == when);
  return 0;
}
