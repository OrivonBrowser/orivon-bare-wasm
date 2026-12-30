// Streams on memory and on callbacks.
// covers: f:fmemopen f:open_memstream f:fopencookie
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>
static void show(const char *what, const char *s, size_t n) { printf("%s:", what); for (size_t i = 0; i < n; i++) if (s[i] >= 32 && s[i] < 127) putchar(s[i]); else printf("\\%02x", (unsigned char)s[i]); putchar('\n'); }
struct jar { char data[256]; size_t len, pos; int fail, log, closed, short_by; };
static ssize_t rd(void *c, char *b, size_t n) { struct jar *j = c; if (j->log) printf(" [read]"); if (j->fail) { errno = EIO; return -1; } if (n > j->len - j->pos) n = j->len - j->pos; if (j->short_by && n > 2) n = 2; memcpy(b, j->data + j->pos, n); j->pos += n; return n; }
static ssize_t wr(void *c, const char *b, size_t n) { struct jar *j = c; if (j->log) printf(" [write %zu]", n); if (j->fail) { errno = EIO; return 0; } if (j->short_by && n > 3) n = 3; if (n > sizeof j->data - j->pos) n = sizeof j->data - j->pos; memcpy(j->data + j->pos, b, n); j->pos += n; if (j->pos > j->len) j->len = j->pos; return n; }
static int sk(void *c, off64_t *o, int w) { struct jar *j = c; long long at = *o + (w == SEEK_CUR ? (long long)j->pos : w == SEEK_END ? (long long)j->len : 0); if (j->log) printf(" [seek %lld %d]", (long long)*o, w); if (at < 0 || at > (long long)sizeof j->data) { errno = EINVAL; return -1; } j->pos = at; *o = at; return 0; }
static int cl(void *c) { struct jar *j = c; j->closed++; if (j->log) printf(" [close]"); return j->fail ? -1 : 0; }
int main(void) {
  char buf[32]; FILE *f; int r; long t;
  strcpy(buf, "hello world"); f = fmemopen(buf, 11, "r"); { char s[32] = {0}; size_t n = fread(s, 1, 31, f); printf("r %zu %s %d\n", n, s, !!feof(f)); }
  fseek(f, 0, SEEK_END); printf("end %ld\n", ftell(f)); errno = 0; r = fseek(f, 1, SEEK_END); printf("past %d %d\n", r, errno == EINVAL); errno = 0; r = fseek(f, -1, SEEK_SET); printf("neg %d %d\n", r, errno == EINVAL);
  errno = 0; r = fputc('x', f); printf("ro write %d\n", r); r = fileno(f); printf("fileno %d\n", r); fclose(f);
  memset(buf, '#', sizeof buf); f = fmemopen(buf, 8, "w"); show("w opened", buf, 9); fputs("abc", f); show("unflushed", buf, 4); fflush(f); show("flushed", buf, 9); printf("tell %ld\n", ftell(f));
  errno = 0; r = fputs("defghijk", f); r = fflush(f); printf("overflow flush %d %d\n", r, !!ferror(f)); show("full", buf, 9); fclose(f);
  memset(buf, '#', sizeof buf); f = fmemopen(buf, 8, "w"); setbuf(f, NULL); { size_t n = fwrite("0123456789", 1, 10, f); printf("nbf short %zu %d\n", n, !!ferror(f)); } show("nbf", buf, 9); fclose(f);
  strcpy(buf, "xyz"); f = fmemopen(buf, 16, "a"); printf("a pos %ld\n", ftell(f)); fseek(f, 0, SEEK_SET); fputs("12", f); fclose(f); show("a", buf, 8);
  strcpy(buf, "xyz"); f = fmemopen(buf, 16, "a+"); { int c = fgetc(f); printf("a+ %d", c); fseek(f, 0, SEEK_SET); printf(" %c\n", fgetc(f)); } fclose(f);
  memcpy(buf, "abcdef", 7); f = fmemopen(buf, 6, "r+"); fputc('A', f); fseek(f, 0, SEEK_SET); printf("r+ %c", fgetc(f)); fseek(f, 0, SEEK_END); printf(" %ld\n", ftell(f)); fclose(f); show("r+", buf, 7);
  strcpy(buf, "junk"); f = fmemopen(buf, 16, "w+"); r = fgetc(f); printf("w+ %d %d\n", r, buf[0]); fputs("new", f); rewind(f); { char s[16] = {0}; size_t n = fread(s, 1, 15, f); printf("w+ read %zu %s\n", n, s); } fclose(f);
  f = fmemopen(NULL, 10, "w+"); printf("null %d", !!f); fputs("in dark", f); fflush(f); rewind(f); { char s[16] = {0}; size_t n = fread(s, 1, 15, f); printf(" %zu %s\n", n, s); } fclose(f);
  errno = 0; f = fmemopen(buf, 0, "r"); printf("size 0 %d", !!f); if (f) { printf(" %d", fgetc(f)); fclose(f); } putchar('\n');
  errno = 0; f = fmemopen(buf, 4, "q"); printf("bad mode %d %d\n", !f, errno == EINVAL);
  memcpy(buf, "a\0b\0c", 5); f = fmemopen(buf, 5, "r"); { int n = 0; while (fgetc(f) != EOF) n++; printf("nuls %d\n", n); } fclose(f);
  { char s[20] = "12 34"; int a, b; f = fmemopen(s, 5, "r"); r = fscanf(f, "%d %d", &a, &b); printf("scanf %d %d %d\n", r, a, b); fclose(f); }
  /* open_memstream */
  char *m = (char *)1; size_t n = 99; f = open_memstream(&m, &n); fflush(f); printf("ms empty %zu %d\n", n, m[0]);
  fprintf(f, "%s %d", "abc", 7); fflush(f); printf("ms %zu %s\n", n, m);
  r = fseek(f, 1, SEEK_SET); fflush(f); printf("seek back %d %s\n", r, m); fputc('B', f); fflush(f); printf("over %s\n", m);
  fseek(f, 0, SEEK_END); fflush(f); printf("end %d\n", n >= 2);
  r = fseek(f, 8, SEEK_SET); fputc('Z', f); fflush(f); printf("gap %d %zu ", r, n); show("", m, n + 1);
  errno = 0; r = fseek(f, -100, SEEK_CUR); printf("neg %d %d\n", r, errno == EINVAL);
  errno = 0; r = fgetc(f); printf("read %d\n", r); clearerr(f);
  fseek(f, 0, SEEK_END); for (int i = 0; i < 100000; i++) fprintf(f, "%d,", i); r = fclose(f); printf("big %d %zu %s %d\n", r, n, m + n - 7, m[n]); free(m);
  f = open_memstream(&m, &n); r = fclose(f); printf("closed empty %d %zu %d\n", r, n, m[0]); free(m);
  /* fopencookie */
  struct jar j; cookie_io_functions_t io = {rd, wr, sk, cl};
  memset(&j, 0, sizeof j); f = fopencookie(&j, "w+", io); fputs("cookie jar", f); printf("buffered %zu", j.len); r = fflush(f); printf(" flushed %d %zu %.*s\n", r, j.len, (int)j.len, j.data);
  r = fseek(f, 7, SEEK_SET); { char s[16] = {0}; size_t k = fread(s, 1, 15, f); printf("seek %d read %zu %s tell %ld eof %d\n", r, k, s, ftell(f), !!feof(f)); }
  r = fclose(f); printf("close %d %d\n", r, j.closed);
  memset(&j, 0, sizeof j); strcpy(j.data, "0123456789"); j.len = 10; j.short_by = 1; f = fopencookie(&j, "w+", io);
  rewind(f); { char s[16] = {0}; size_t k = fread(s, 1, 10, f); printf("short reads %zu %s\n", k, s); } fclose(f);
  memset(&j, 0, sizeof j); j.fail = 1; f = fopencookie(&j, "w", io); fputs("x", f); errno = 0; r = fflush(f); printf("write fails %d %d %d\n", r, errno == EIO, !!ferror(f)); clearerr(f); errno = 0; r = fclose(f); printf("close fails %d %d\n", r, j.closed);
  memset(&j, 0, sizeof j); j.fail = 1; f = fopencookie(&j, "r", io); errno = 0; r = fgetc(f); printf("read fails %d %d %d %d\n", r, errno == EIO, !!ferror(f), !!feof(f)); j.fail = 0; fclose(f);
  { cookie_io_functions_t none = {0}; f = fopencookie(&j, "w+", none); r = fputs("gone", f); r = fflush(f); clearerr(f); rewind(f); r = fgetc(f); printf("no read %d %d\n", r, !!feof(f)); clearerr(f); errno = 0; r = fseek(f, 0, SEEK_SET); printf("no seek %d\n", r); r = fclose(f); printf("no close %d\n", r); }
  memset(&j, 0, sizeof j); errno = 0; f = fopencookie(&j, "q", io); printf("bad mode %d %d\n", !f, errno == EINVAL);
  memset(&j, 0, sizeof j); strcpy(j.data, "abc"); j.len = 3; f = fopencookie(&j, "r", io); r = fputc('z', f); printf("ro %d %d\n", r, fileno(f)); fclose(f);
  memset(&j, 0, sizeof j); strcpy(j.data, "abc"); j.len = 3; f = fopencookie(&j, "a", io); fputs("d", f); fclose(f); printf("append %.*s\n", (int)j.len, j.data);
  memset(&j, 0, sizeof j); f = fopencookie(&j, "w", io); fputs("left open at exit", f); j.log = 0; fflush(NULL); printf("flush all %.*s\n", (int)j.len, j.data); fclose(f);
  return 0;
}
