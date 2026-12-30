// The printf family's other members: to a descriptor, to memory they allocate, from a va_list; puts, fputs and perror.
// native: -fno-inline
// covers: f:fprintf f:vfprintf f:vprintf f:vsnprintf f:vsprintf f:dprintf f:vdprintf f:asprintf f:vasprintf f:perror f:puts f:fputs f:putchar
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#define V(name, ret, decl, call) static ret name decl { va_list a; va_start(a, f); ret r = call; va_end(a); return r; }
V(vf, int, (FILE *s, const char *f, ...), vfprintf(s, f, a))
V(vp, int, (const char *f, ...), vprintf(f, a))
V(vsn, int, (char *b, size_t n, const char *f, ...), vsnprintf(b, n, f, a))
V(vs, int, (char *b, const char *f, ...), vsprintf(b, f, a))
V(vd, int, (int fd, const char *f, ...), vdprintf(fd, f, a))
V(vas, int, (char **p, const char *f, ...), vasprintf(p, f, a))
int main(void) {
  signal(SIGPIPE, SIG_IGN);
  setvbuf(stdout, NULL, _IOLBF, 0);
  int r = vp("vprintf %d %s\n", 1, "x"); printf("%d\n", r);
  r = vf(stdout, "vfprintf %5.2f|\n", 2.0); printf("%d\n", r);
  r = fprintf(stdout, "fprintf %lld\n", 1LL << 62); printf("%d\n", r);
  char b[32]; r = vsn(b, 6, "%s", "abcdefgh"); printf("vsnprintf %d %s\n", r, b);
  r = vsn(NULL, 0, "%d%d", 100, 200); printf("vsnprintf0 %d\n", r);
  r = vs(b, "%c%c", 'h', 'i'); printf("vsprintf %d %s\n", r, b);
  r = puts("puts line"); printf("puts %d\n", r >= 0);
  r = fputs("fputs text\n", stdout); printf("fputs %d\n", r >= 0);
  r = putchar('A'); printf(" %d\n", r); r = putchar(0x141); printf(" %d\n", r); r = putchar(-1); printf("\n%d\n", r);
  int p[2]; if (pipe(p)) return 1;
  r = dprintf(p[1], "dprintf %d %s|", 9, "nine"); printf("%d\n", r);
  r = vd(p[1], "vdprintf %x|", 255); printf("%d\n", r);
  char in[128] = {0}; ssize_t n = read(p[0], in, sizeof in - 1); printf("%zd %s\n", n, in);
  close(p[0]); errno = 0; r = dprintf(p[1], "gone"); printf("epipe %d %d\n", r, errno == EPIPE);
  errno = 0; r = dprintf(-1, "x"); printf("badfd %d %d\n", r, errno == EBADF);
  errno = 0; r = vd(999, "x"); printf("badfd2 %d %d\n", r, errno == EBADF);
  close(p[1]);
  /* dprintf longer than any stream buffer arrives whole, in order. */
  int fd = open("family.out", O_RDWR | O_CREAT | O_TRUNC, 0600);
  r = dprintf(fd, "%0100000d|end", 7); printf("long %d %lld\n", r, (long long)lseek(fd, 0, SEEK_CUR));
  char tail[9] = {0}; pread(fd, tail, 8, r - 8); printf("tail %s\n", tail); close(fd); remove("family.out");
  char *s = NULL; r = asprintf(&s, "%d-%s", 5, "five"); printf("asprintf %d %s\n", r, s); free(s);
  r = asprintf(&s, "%s", ""); printf("empty %d %zu\n", r, strlen(s)); free(s);
  r = vas(&s, "%050000d", 3); printf("vasprintf %d %zu %s\n", r, strlen(s), s + r - 3); free(s);
  errno = 0; s = (char *)1; r = asprintf(&s, "%2147483647d%2147483647d", 1, 1); printf("huge %d\n", r);
  fflush(stdout);
  if (!freopen("family.err", "w", stderr)) return 1;
  errno = ENOENT; perror("open"); errno = 0; perror(""); errno = EACCES; perror(NULL); printf("errno kept %d\n", errno == EACCES);
  errno = EPIPE; perror("a: b");
  fclose(stderr);
  FILE *e = fopen("family.err", "r"); while (fgets(b, sizeof b, e)) fputs(b, stdout); fclose(e); remove("family.err");
  return 0;
}
