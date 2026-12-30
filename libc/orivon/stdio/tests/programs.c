// Three programs' use of streams, cut small: Lua's io library (read a number, lines, popen, tmpfile), a daemon that rotates its
// log, and a tool that collects a command's output into memory.
// build: fork
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <ctype.h>
#include <errno.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
/* liolib's test_eof, read_number and read_line */
static int test_eof(FILE *f) { int c = getc(f); ungetc(c, f); return c != EOF; }
static int read_number(FILE *f, double *out) {
  char b[200]; int n = 0, c;
  flockfile(f);
  do c = getc_unlocked(f); while (isspace(c));
  while (n < 199 && c != EOF && strchr("+-0123456789.xXpPeEabcdfABCDF", c)) { b[n++] = c; c = getc_unlocked(f); }
  ungetc(c, f); funlockfile(f); b[n] = 0;
  char *end; *out = strtod(b, &end); return n && !*end;
}
static void lua(void) {
  FILE *t = tmpfile(); fputs("  12 0x1F\n -3.5e2 word\nlast line", t); fseek(t, 0, SEEK_SET);
  double d; int i = 0; while (i < 3 && read_number(t, &d)) { printf("number %g\n", d); i++; }
  char *l = NULL; size_t n = 0; while (test_eof(t) && getline(&l, &n, t) > 0) printf("line [%.*s]\n", (int)strcspn(l, "\n"), l);
  printf("end %ld %d\n", ftell(t), !!feof(t)); clearerr(t); setvbuf(t, NULL, _IONBF, 0); fseek(t, 2, SEEK_SET); char b[8] = {0}; size_t got = fread(b, 1, 2, t); printf("seek read %zu %s\n", got, b); fclose(t);
  fflush(NULL); FILE *p = popen("printf 'a\\nb\\n'; exit 2", "r"); while (getline(&l, &n, p) > 0) printf("popen %s", l); int s = pclose(p); printf("popen status %d\n", WEXITSTATUS(s)); free(l);
}
static FILE *logf;
static void say(const char *m) {
  if (ftell(logf) > 40) { fclose(logf); rename("d.log", "d.log.1"); logf = fopen("d.log", "a"); printf("rotated\n"); }
  if (!ftell(logf)) fputs("# header\n", logf);
  fprintf(logf, "%s\n", m); fflush(logf);
}
static void dump(const char *p) { FILE *f = fopen(p, "r"); char b[80]; printf("%s:", p); while (f && fgets(b, sizeof b, f)) { b[strcspn(b, "\n")] = '|'; fputs(b, stdout); } putchar('\n'); if (f) fclose(f); }
static void logger(void) {
  logf = fopen("d.log", "a"); setvbuf(logf, NULL, _IOLBF, 0); say("first message"); say("second message"); fclose(logf);
  logf = fopen("d.log", "a"); say("after a restart"); say("and more"); say("and yet more"); fclose(logf); dump("d.log.1"); dump("d.log"); remove("d.log"); remove("d.log.1");
}
static void collect(void) {
  char *out = NULL; size_t len = 0; FILE *m = open_memstream(&out, &len), *p = popen("echo to-out; echo to-err >&2", "r"); int c; while ((c = fgetc(p)) != EOF) fputc(c, m); pclose(p);
  p = popen("echo merged >&2 2>&1; (echo sub >&2) 2>&1", "r"); char b[64]; while (fgets(b, sizeof b, p)) fputs(b, m); pclose(p); fclose(m); printf("collected %zu [%s]\n", len, out); free(out);
}
int main(void) { setlocale(LC_ALL, ""); lua(); logger(); collect(); return 0; }
