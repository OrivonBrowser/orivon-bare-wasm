// Characters and lines in and out, and pushing back.
// native: -fno-inline
// covers: f:fgetc f:fgetc_unlocked f:getc f:getc_unlocked f:fputc f:fputc_unlocked f:putc f:putc_unlocked f:getchar f:getchar_unlocked
// covers: f:putchar_unlocked f:fgets f:fgets_unlocked f:fputs_unlocked f:getline f:getdelim f:getw f:putw f:ungetc f:gets f:fread f:fread_unlocked f:fwrite f:fwrite_unlocked
// limit: 90
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
extern char *gets(char *);
static void put(const char *p, const char *d, size_t n) { FILE *f = fopen(p, "w"); fwrite(d, 1, n, f); fclose(f); }
static void show(const char *s, size_t n) { for (size_t i = 0; i < n; i++) if (s[i] >= 32 && s[i] < 127) putchar(s[i]); else printf("\\%02x", (unsigned char)s[i]); putchar('\n'); }
int main(void) {
  FILE *f = fopen("c", "w+");
  int p1 = fputc('a', f), p2 = putc(0x100 + 'b', f), p3 = fputc_unlocked(0xff, f), p4 = putc_unlocked(-1, f); printf("put %d %d %d %d\n", p1, p2, p3, p4);
  printf("fputs_unlocked %d\n", fputs_unlocked("\n line2\n", f) >= 0);
  rewind(f);
  int x1 = fgetc(f), x2 = getc(f), x3 = fgetc_unlocked(f), x4 = getc_unlocked(f);
  printf("get %d %d %d %d\n", x1, x2, x3, x4);
  char b[64]; memset(b, 'z', sizeof b);
  int g1 = fgets(b, 1, f) == b; printf("fgets1 %d %d\n", g1, b[0]);
  memset(b, 'z', sizeof b); g1 = fgets(b, 0, f) == NULL; printf("fgets0 %d %c\n", g1, b[0]);
  printf("fgets-neg %d\n", fgets(b, -5, f) == NULL);
  fgets(b, sizeof b, f); show(b, strlen(b)); fgets_unlocked(b, 4, f); show(b, strlen(b)); fgets(b, sizeof b, f); show(b, strlen(b));
  memset(b, 'z', 4); g1 = fgets(b, 4, f) == NULL; printf("eof %d %c %d %d\n", g1, b[0], !!feof(f), !!ferror(f));
  x1 = fgetc(f); x2 = getc(f); printf("eofgetc %d %d\n", x1, x2);
  /* End of file stays until it is cleared, even when the file grows. */
  { FILE *a = fopen("c", "a"); fputs("more\n", a); fclose(a); }
  printf("sticky %d\n", fgetc(f)); clearerr(f); printf("after clear %d\n", fgetc(f));
  /* ungetc */
  rewind(f);
  x1 = ungetc(EOF, f); x2 = fgetc(f); printf("ungetc %d %d\n", x1, x2);
  x1 = ungetc('Q', f); long at = ftell(f); printf("push %d %ld\n", x1, at);
  x1 = fgetc(f); x2 = fgetc(f); printf("%d %d\n", x1, x2);
  int depth = 0; while (depth < 8 && ungetc('0' + depth, f) != EOF) depth++;
  printf("depth %d:", depth); for (int i = 0; i < depth; i++) putchar(fgetc(f)); printf(" then %d\n", fgetc(f));
  x1 = ungetc(0x1fe, f); x2 = fgetc(f); printf("wide value %d %d\n", x1, x2);
  ungetc('Z', f); fseek(f, 0, SEEK_CUR); x1 = fgetc(f); printf("discarded %d\n", x1);
  while (fgetc(f) != EOF) ; x1 = !!feof(f); x2 = ungetc('k', f); printf("eof then push %d %d %d", x1, x2, !!feof(f)); x1 = fgetc(f); x2 = fgetc(f); printf(" %d %d %d\n", x1, x2, !!feof(f));
  fclose(f);
  /* errors: the stream is for the other direction */
  f = fopen("c", "r"); errno = 0; { int r = fputc('x', f); int e = errno; printf("putc on read %d %d %d\n", r, e == EBADF, !!ferror(f)); }
  clearerr(f); errno = 0; { size_t r = fwrite("ab", 1, 2, f); fflush(f); printf("fwrite on read %zu %d\n", r, !!ferror(f)); } fclose(f);
  f = fopen("c", "a"); errno = 0; { int r = fgetc(f); int e = errno; printf("getc on write %d %d %d %d\n", r, e == EBADF, !!ferror(f), !!feof(f)); }
  errno = 0; { char q[4]; printf("fgets on write %d\n", fgets(q, 4, f) == NULL); } fclose(f);
  /* getline, getdelim */
  put("l", "one\n\ntwo\0mid\nlast", 17); f = fopen("l", "r");
  char *s = NULL; size_t n = 0; ssize_t r;
  while ((r = getline(&s, &n, f)) != -1) { printf("line %zd %d ", r, n > (size_t)r); show(s, r + 1); }
  printf("end %zd %d %d\n", r, !!feof(f), !!ferror(f));
  rewind(f); while ((r = getdelim(&s, &n, '\0', f)) != -1) { printf("nul %zd ", r); show(s, r); }
  rewind(f); r = getdelim(&s, &n, 'o', f); printf("o %zd %s\n", r, s); r = getdelim(&s, &n, 'o', f); printf("o %zd ", r); show(s, r);
  errno = 0; r = getline(NULL, &n, f); printf("einval %zd %d\n", r, errno == EINVAL);
  clearerr(f); errno = 0; r = getline(&s, NULL, f); printf("einval %zd %d\n", r, errno == EINVAL);
  fclose(f);
  free(s); s = malloc(2); n = 2; f = fopen("l", "r"); r = getline(&s, &n, f); printf("grow %zd %s", r, s); fclose(f);
  free(s); s = NULL; n = 77; f = fopen("l", "r"); r = getline(&s, &n, f); printf("null with size %zd %d\n", r, n >= 5); fclose(f);
  /* a 100 MB line */
  { size_t big = 100u << 20; char *chunk = malloc(1 << 20); memset(chunk, 'x', 1 << 20); f = fopen("big", "w");
    for (int i = 0; i < 100; i++) fwrite(chunk, 1, 1 << 20, f); fputc('\n', f); fputs("after", f); fclose(f); free(chunk);
    free(s); s = NULL; n = 0; f = fopen("big", "r"); r = getline(&s, &n, f); printf("100MB %d %c %c %d\n", r == (ssize_t)big + 1, s[0], s[big - 1], s[big] == '\n');
    r = getline(&s, &n, f); printf("%zd %s\n", r, s); fclose(f); remove("big"); free(s); }
  /* getw, putw */
  f = fopen("w", "w+"); x1 = putw(5, f); x2 = putw(-1, f); x3 = putw(INT_MIN, f); printf("putw %d %d %d\n", x1, x2, x3); printf("size %ld\n", ftell(f)); rewind(f);
  { int a = getw(f), c = getw(f), d = getw(f), e = getw(f); printf("getw %d %d %d %d %d %d\n", a, c, d, e, !!feof(f), !!ferror(f)); } fclose(f);
  put("w", "abc", 3); f = fopen("w", "r"); { int a = getw(f); printf("short %d %d\n", a, !!feof(f)); } fclose(f);
  /* fread, fwrite */
  f = fopen("r", "w+"); size_t w1 = fwrite("abcdefgh", 3, 2, f), w2 = fwrite("x", 0, 5, f), w3 = fwrite("x", 5, 0, f), w4 = fwrite_unlocked("ij", 1, 2, f); printf("fwrite %zu %zu %zu %zu\n", w1, w2, w3, w4); rewind(f);
  memset(b, 0, sizeof b); { size_t a = fread(b, 3, 5, f); printf("fread %zu %s %d\n", a, b, !!feof(f)); }
  rewind(f); w1 = fread(b, 0, 9, f); w2 = fread(b, 9, 0, f); printf("zero %zu %zu %ld\n", w1, w2, ftell(f));
  memset(b, 0, sizeof b); { size_t a = fread_unlocked(b, 1, 3, f); printf("unl %zu %s\n", a, b); } fclose(f);
  { static char w[300000], rd[300000]; for (int i = 0; i < 300000; i++) w[i] = i * 7 % 251; f = fopen("r", "w+"); fputc('a', f); size_t a = fwrite(w, 1, sizeof w, f); fseek(f, 0, SEEK_SET); fgetc(f);
    size_t c = fread(rd, 1, sizeof rd, f); printf("large %zu %zu %d\n", a, c, !memcmp(w, rd, sizeof w)); fclose(f); }
  /* stdin and stdout */
  put("in", "AB\nfirst gets\n\nlast", 19); if (!freopen("in", "r", stdin)) return 1;
  { int a = getchar(), c = getchar_unlocked(); putchar_unlocked(a); putchar_unlocked(c); putchar_unlocked('\n'); getchar(); }
  printf("gets %d [%s]\n", gets(b) == b, b); printf("gets %d [%s]\n", gets(b) == b, b); printf("gets %d [%s]\n", gets(b) == b, b); x1 = gets(b) == NULL; x2 = getchar(); printf("gets %d %d\n", x1, x2);
  remove("c"); remove("l"); remove("w"); remove("r"); remove("in");
  return 0;
}
