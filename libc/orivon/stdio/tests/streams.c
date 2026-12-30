// Opening, closing, positions, buffering and error state of file streams.
// native: -fno-inline
// covers: f:fopen f:fdopen f:freopen f:fclose f:fflush f:fflush_unlocked f:fseek f:fseeko f:ftell f:ftello f:fgetpos f:fsetpos f:rewind
// covers: f:setvbuf f:setbuf f:setbuffer f:setlinebuf f:fileno f:fileno_unlocked f:feof f:feof_unlocked f:ferror f:ferror_unlocked f:clearerr f:clearerr_unlocked
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdio_ext.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
static long long size(const char *p) { struct stat s; return stat(p, &s) ? -1 : (long long)s.st_size; }
static const char *E(void) { return errno == 0 ? "0" : errno == ENOENT ? "ENOENT" : errno == EINVAL ? "EINVAL" : errno == EEXIST ? "EEXIST" : errno == EISDIR ? "EISDIR" : errno == ENOTDIR ? "ENOTDIR" : errno == ENAMETOOLONG ? "ENAMETOOLONG" : errno == EBADF ? "EBADF" : errno == ESPIPE ? "ESPIPE" : errno == ENOSPC ? "ENOSPC" : errno == EPIPE ? "EPIPE" : errno == EACCES ? "EACCES" : errno == EOVERFLOW ? "EOVERFLOW" : errno == EAGAIN ? "EAGAIN" : errno == ENXIO ? "ENXIO" : "other"; }
static void content(const char *p) { FILE *f = fopen(p, "r"); char b[80]; size_t n = f ? fread(b, 1, sizeof b - 1, f) : 0; b[n] = 0; printf(" '%s'\n", b); if (f) fclose(f); }
static void try(const char *path, const char *mode) {
  errno = 0; FILE *f = fopen(path, mode);
  if (!f) { printf("fopen %s %s: null %s\n", path, mode, E()); return; }
  int fl = fcntl(fileno(f), F_GETFL), fd = fcntl(fileno(f), F_GETFD);
  printf("fopen %s %s: acc %d app %d cloexec %d pos %ld\n", path, mode, fl & O_ACCMODE, !!(fl & O_APPEND), fd & FD_CLOEXEC, ftell(f)); fclose(f);
}
static void reset(void) { FILE *f = fopen("s", "w"); fputs("0123456789", f); fclose(f); }
int main(void) {
  umask(022); mkdir("dir", 0755);
  static const char *modes[] = {"r", "r+", "w", "w+", "a", "a+", "rb", "r+b", "rb+", "re", "we", "wx", "w+x", "ax", "rm", "rc", "q", "", "+r", "rz", "r,ccs=UTF-8"};
  for (unsigned i = 0; i < sizeof modes / sizeof *modes - 1; i++) { reset(); try("s", modes[i]); printf(" size %lld\n", size("s")); }
  unlink("new"); try("new", "r"); try("new", "r+"); try("new", "w"); { struct stat st; stat("new", &st); printf("mode %o\n", st.st_mode & 0777); }
  unlink("new"); try("new", "a"); unlink("new"); try("new", "wx"); try("new", "wx"); unlink("new");
  try("", "r"); try("", "w"); try("dir", "r"); try("dir", "w"); try("dir", "r+"); try("s/x", "r"); try("no/such", "w");
  { char l[600]; memset(l, 'n', 599); l[599] = 0; errno = 0; FILE *f = fopen(l, "w"); printf("long %d %s\n", !f, E()); }
  /* a+ reads from the start and writes at the end */
  reset(); FILE *f = fopen("s", "a+"); int c0 = fgetc(f); printf("a+ %c %ld", c0, ftell(f)); fseek(f, 2, SEEK_SET); fputs("AB", f); printf(" %ld", ftell(f)); fflush(f); printf(" %ld", ftell(f));
  fseek(f, 0, SEEK_SET); c0 = fgetc(f); printf(" %c", c0); content("s"); fclose(f);
  reset(); f = fopen("s", "a"); printf("a pos after write:"); fputs("xy", f); printf(" %ld\n", ftell(f)); fclose(f);
  /* r+ switching between reading and writing */
  reset(); f = fopen("s", "r+"); { int a = fgetc(f); fseek(f, 0, SEEK_CUR); fputc('X', f); fflush(f); int c = fgetc(f); printf("r+ %c %c %ld", a, c, ftell(f)); } content("s"); fclose(f);
  /* fdopen */
  reset(); int fd = open("s", O_RDONLY);
  errno = 0; f = fdopen(fd, "w"); printf("fdopen w on ro %d %s\n", !f, E());
  errno = 0; f = fdopen(fd, "r+"); printf("fdopen r+ on ro %d %s\n", !f, E());
  errno = 0; f = fdopen(fd, "q"); printf("fdopen q %d %s\n", !f, E());
  errno = 0; f = fdopen(999, "r"); printf("fdopen bad %d %s\n", !f, E());
  errno = 0; f = fdopen(-1, "r"); printf("fdopen -1 %d %s\n", !f, E());
  lseek(fd, 3, SEEK_SET); f = fdopen(fd, "r"); long at = ftell(f); c0 = fgetc(f); printf("fdopen %d %d %ld %c\n", !!f, fileno(f) == fd, at, c0); fclose(f);
  errno = 0; { int r = close(fd); printf("closed with it %d %s\n", r, E()); }
  fd = open("s", O_WRONLY); f = fdopen(fd, "w"); printf("w does not truncate %lld\n", size("s")); fclose(f);
  fd = open("s", O_WRONLY); f = fdopen(fd, "a"); printf("a sets append %d", !!(fcntl(fd, F_GETFL) & O_APPEND)); fputs("!", f); fclose(f); content("s");
  fd = open("s", O_RDWR); f = fdopen(fd, "we"); fclose(f);
  /* fclose */
  f = fopen("s", "r"); close(fileno(f)); errno = 0; { int r = fclose(f); printf("fclose of closed fd %d %s\n", r, E()); }
  f = fopen("s", "w"); fputs("lost", f); close(fileno(f)); errno = 0; { int r = fclose(f); printf("fclose unflushable %d %s\n", r, E()); }
  /* fflush */
  reset(); f = fopen("s", "r"); fgetc(f); fflush(f); printf("fflush input moves fd %lld\n", (long long)lseek(fileno(f), 0, SEEK_CUR)); fclose(f);
  reset(); f = fopen("s", "r"); fgetc(f); fclose(f);
  { FILE *a = fopen("a1", "w"), *b = fopen("a2", "w"); fputs("aa", a); fputs("bbb", b); printf("before %lld %lld", size("a1"), size("a2")); int r = fflush(NULL); printf(" all %d %lld %lld\n", r, size("a1"), size("a2"));
    fputs("c", a); fflush_unlocked(a); printf("unlocked %lld\n", size("a1")); fclose(a); fclose(b); }
  /* error state */
  if (!access("/dev/full", F_OK)) {
    f = fopen("/dev/full", "w"); fputs("x", f); errno = 0; int r = fflush(f); printf("full %d %s %d\n", r, E(), !!ferror(f)); clearerr(f); printf("cleared %d\n", ferror(f)); fclose(f);
    f = fopen("/dev/full", "w"); static char big[100000]; errno = 0; size_t n = fwrite(big, 1, sizeof big, f); printf("full big %d %s %d\n", n < sizeof big, E(), !!ferror(f)); fclose(f);
    f = fopen("/dev/full", "w"); fputs("y", f); errno = 0; r = fclose(f); printf("full close %d %s\n", r, E());
  } else puts("no /dev/full");
  signal(SIGPIPE, SIG_IGN);
  { int p[2]; pipe(p); f = fdopen(p[1], "w"); close(p[0]); fputs("z", f); errno = 0; int r = fflush(f); printf("epipe %d %s %d\n", r, E(), !!ferror_unlocked(f)); clearerr_unlocked(f); printf("%d\n", ferror(f)); errno = 0; r = fprintf(f, "%10000d", 1); printf("epipe printf %d %s\n", r, E()); fclose(f); }
  { int p[2]; pipe(p); fcntl(p[0], F_SETFL, O_NONBLOCK); f = fdopen(p[0], "r"); errno = 0; int c = fgetc(f); printf("eagain %d %s %d %d\n", c, E(), !!ferror(f), !!feof(f)); clearerr(f); write(p[1], "g", 1); c = fgetc(f); printf("then %c\n", c);
    errno = 0; long t = ftell(f); printf("pipe ftell %ld %s\n", t, E()); errno = 0; int r = fseek(f, 0, SEEK_SET); printf("pipe fseek %d %s\n", r, E()); fpos_t pos; errno = 0; r = fgetpos(f, &pos); printf("pipe fgetpos %d %s\n", r, E()); errno = 0; rewind(f); printf("pipe rewind %s\n", E()); fclose(f); close(p[1]); }
  /* positions */
  reset(); f = fopen("s", "r+");
  printf("fresh %d %d\n", !!feof_unlocked(f), !!ferror_unlocked(f));
  errno = 0; { int r = fseek(f, 0, 77); printf("whence %d %s\n", r, E()); } errno = 0; { int r = fseek(f, -1, SEEK_SET); printf("negative %d %s %ld\n", r, E(), ftell(f)); }
  errno = 0; { int r = fseek(f, -11, SEEK_END); printf("before start %d %s\n", r, E()); }
  fseek(f, -3, SEEK_END); at = ftell(f); c0 = fgetc(f); printf("end-3 %ld %c\n", at, c0);
  fseek(f, 2, SEEK_SET); fgetc(f); fseek(f, 2, SEEK_CUR); at = ftell(f); c0 = fgetc(f); printf("cur %ld %c\n", at, c0);
  while (fgetc(f) != EOF) ; printf("eof %d %d", !!feof(f), !!feof_unlocked(f)); fseek(f, 0, SEEK_SET); printf(" after seek %d\n", !!feof(f));
  { fpos_t pos; fseek(f, 4, SEEK_SET); int r = fgetpos(f, &pos); fgetc(f); fgetc(f); ungetc('u', f); int s = fsetpos(f, &pos); c0 = fgetc(f); printf("pos %d %d %c\n", r, s, c0); }
  fseek(f, 0, SEEK_CUR); fputc('-', f); clearerr(f); rewind(f); printf("rewind %ld\n", ftell(f));
  { int r = fseek(f, 20, SEEK_SET); c0 = fgetc(f); at = ftell(f); printf("past end %d %d %ld %lld\n", r, c0, at, size("s")); fseek(f, 20, SEEK_SET); fputc('E', f); fflush(f); printf("hole %lld\n", size("s")); }
  { off_t at = 5000000000LL; int r = fseeko(f, at, SEEK_SET); printf("5G %d %d\n", r, ftello(f) == at); r = fputc('G', f); r = fflush(f); printf("5G write %d %d %d\n", r, size("s") == at + 1, ftello(f) == at + 1);
    fseeko(f, -1, SEEK_END); c0 = fgetc(f); printf("5G read %c\n", c0); fpos_t pos; fgetpos(f, &pos); rewind(f); fsetpos(f, &pos); printf("5G pos %d\n", ftello(f) == at + 1); }
  fclose(f); unlink("s");
  /* buffering, seen through the file's size */
  f = fopen("v", "w"); { int r = setvbuf(f, NULL, _IONBF, 0); fputc('a', f); printf("nbf %d %lld %zu\n", r, size("v"), __fbufsize(f) <= 1 ? (size_t)1 : (size_t)0); fputs("bc", f); printf("%lld\n", size("v")); } fclose(f);
  f = fopen("v", "w"); { int r = setvbuf(f, NULL, _IOLBF, 0); fputs("ab", f); long long a = size("v"); fputs("c\nd", f); printf("lbf %d %d %lld %lld\n", r, !!__flbf(f), a, size("v")); } fclose(f);
  { static char u[256]; f = fopen("v", "w"); int r = setvbuf(f, u, _IOFBF, sizeof u); fputs("hello", f); printf("fbf %d %lld %d", r, size("v"), !!memmem(u, sizeof u, "hello", 5)); for (int i = 0; i < 300; i++) fputc('.', f); printf(" %d %zu\n", size("v") >= 200, __fpending(f) < 256 ? (size_t)1 : (size_t)0); fclose(f); printf("closed %lld\n", size("v")); }
  f = fopen("v", "w"); errno = 0; { int r = setvbuf(f, NULL, 77, 10); printf("bad mode %d\n", !!r); r = setvbuf(f, NULL, _IOFBF, 1); fputs("xy", f); fclose(f); printf("size1 %d %lld\n", r, size("v")); }
  { static char u[BUFSIZ]; f = fopen("v", "w"); setbuf(f, u); fputs("q", f); printf("setbuf %lld", size("v")); fclose(f); f = fopen("v", "w"); setbuf(f, NULL); fputs("q", f); printf(" null %lld\n", size("v")); fclose(f); }
  { static char u[256], more[600]; memset(more, 'm', 599); f = fopen("v", "w"); setbuffer(f, u, sizeof u); fputs("1234", f); fflush(f); fputs("5678", f); long long a = size("v"); fputs(more, f); printf("setbuffer %lld %d\n", a, size("v") >= 256); fclose(f); f = fopen("v", "w"); setbuffer(f, NULL, 0); fputs("q", f); printf("setbuffer null %lld\n", size("v")); fclose(f); }
  f = fopen("v", "w"); setlinebuf(f); fputs("1\n2", f); printf("setlinebuf %lld\n", size("v")); fclose(f);
  /* freopen */
  f = fopen("v", "w"); fputs("old", f); { FILE *g = freopen("v2", "w", f); printf("freopen %d %lld", g == f, size("v")); fputs("new", f); fclose(f); printf(" %lld\n", size("v2")); }
  f = fopen("v2", "r"); errno = 0; { FILE *g = freopen("no/x", "r", f); printf("freopen fail %d %s\n", !g, E()); }
  f = fopen("v2", "r"); fgetc(f); { FILE *g = freopen(NULL, "r", f); printf("freopen null %d\n", !!g); if (g) fclose(g); }
  f = fopen("v2", "r+"); { FILE *g = freopen(NULL, "a", f); if (g) { fputs("+", g); fclose(g); } printf("freopen null a %d", !!g); content("v2"); }
  fflush(stdout); { int keep = dup(1); if (!freopen("out", "w", stdout)) return 1; int one = fileno(stdout); printf("to file"); fflush(stdout); system("echo from-child"); fflush(stdout); dup2(keep, 1); close(keep); clearerr(stdout); printf("freopen stdout fd %d %d", one, fileno_unlocked(stdout)); content("out"); }
  unlink("v"); unlink("v2"); unlink("a1"); unlink("a2"); unlink("out"); rmdir("dir");
  return 0;
}
