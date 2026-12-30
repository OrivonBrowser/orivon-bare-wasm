// iconv converts non-ASCII text, and a locale set with uselocale stays with the thread that set it.
// covers: f:newlocale f:setlocale
#include <iconv.h>
#include <langinfo.h>
#include <locale.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

static void convert(const char *to, const char *from, const char *text, size_t length) {
  char out[64], *in = (char *)text, *at = out;
  size_t left = sizeof out;
  iconv_t cd = iconv_open(to, from);
  size_t result = iconv(cd, &in, &length, &at, &left);
  printf("%s from %s: %d, %d bytes:", to, from, (int)result, (int)(sizeof out - left));
  for (char *byte = out; byte < at; byte++) printf(" %02x", (unsigned char)*byte);
  printf("\n");
  iconv_close(cd);
}

static void *other(void *arg) {
  printf("other thread %d\n", (int)(MB_CUR_MAX > 1));
  return 0;
}

int main(void) {
  setlocale(LC_ALL, "C");
  convert("UTF-8", "ISO-8859-1", "caf\xe9", 4);
  convert("ISO-8859-15", "UTF-8", "\xe2\x82\xac", 3);
  convert("UTF-16LE", "CP1252", "\x80", 1);
  printf("after iconv %d\n", (int)(MB_CUR_MAX > 1));
  locale_t utf8 = newlocale(LC_CTYPE_MASK, "C.UTF-8", 0);
  uselocale(utf8);
  printf("this thread %d\n", (int)(MB_CUR_MAX > 1));
  pthread_t thread;
  pthread_create(&thread, 0, other, 0);
  pthread_join(thread, 0);
  // A character set that cannot be had is refused, so a program does not take UTF-8 for it.
  uselocale(LC_GLOBAL_LOCALE);
  printf("KOI8-R %d\n", setlocale(LC_ALL, "ru_RU.KOI8-R") != NULL);
  printf("ISO-8859-1 %d\n", newlocale(LC_CTYPE_MASK, "xx_XX.ISO-8859-1", 0) != 0);
  printf("C.utf8 %d\n", setlocale(LC_CTYPE, "C.utf8") != NULL);
  return 0;
}
