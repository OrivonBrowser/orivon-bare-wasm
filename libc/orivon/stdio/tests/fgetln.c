// fgetln, a BSD function glibc does not have.
// covers: f:fgetln
// linux: no, glibc has no fgetln: the output is written by hand from fgetln(3)
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
int main(void) {
  FILE *f = fopen("ln", "w"); fwrite("one\n\nthree\0x\n", 1, 13, f); fwrite("\0\n", 1, 2, f); for (int i = 0; i < 5000; i++) fputc('L', f); fputs("\nlast", f); fclose(f);
  f = fopen("ln", "r"); char *s; size_t n;
  while ((s = fgetln(f, &n))) { printf("%zu %d ", n, n && s[n - 1] == '\n'); for (size_t i = 0; i < n && i < 6 && s[i] && s[i] != '\n'; i++) putchar(s[i]); putchar('\n'); }
  printf("end %d %d\n", !!feof(f), !!ferror(f));
  rewind(f); ungetc('U', f); s = fgetln(f, &n); printf("pushed %zu %.4s\n", n, s); s = fgetln(f, &n); printf("then %zu\n", n);
  { int c = fgetc(f); printf("mixed %c\n", c); } fclose(f);
  f = fopen("ln", "a"); errno = 0; s = fgetln(f, &n); printf("write only %d %d\n", !s, !!ferror(f)); fclose(f); remove("ln");
  return 0;
}
