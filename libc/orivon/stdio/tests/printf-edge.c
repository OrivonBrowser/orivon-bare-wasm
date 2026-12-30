// printf and scanf where musl and glibc parted: wide strings under a 0 flag, the zero wide character, a cut null string and the q length.
// covers: f:printf f:snprintf f:sscanf
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <locale.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

static void show(const char *what, int r, const char *o) {
  printf("%s: %d ", what, r);
  for (int i = 0; i < r && i < 60; i++) printf("%02x", (unsigned char)o[i]);
  puts("");
}

int main(void) {
  char o[200];
  const wchar_t *w = L"\u20ac\u20ac\u20ac";
  setlocale(LC_ALL, "C.UTF-8");
#define S(f, ...) do { memset(o, '#', sizeof o); int r = snprintf(o, sizeof o, f, __VA_ARGS__); show(f, r, o); } while (0)
  S("%010ls|", w);
  S("%0#+14ls|", w);
  S("%-010ls|", w);
  S("%014.6ls|", w);
  S("%05lc|", (wint_t)0x20ac);
  S("a%lcb", (wint_t)0);
  S("%3lc|", (wint_t)0);
  S("%-3lc|", (wint_t)0);
  S("[%.3s]", (char *)0);
  S("[%.8s]", (char *)0);
  S("[%s]", (char *)0);
  S("%qd|%qu|%qx", -123456789012LL, 123456789012ULL, 0xabcdef0123LL);
  long long q = 0;
  int n = sscanf("-987654321098", "%qd", &q);
  printf("scan q %d %lld\n", n, q);
  printf("%012ls|\n", w);
  printf("x%lcy\n", (wint_t)0);
  return 0;
}
