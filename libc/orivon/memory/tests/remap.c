// build: eh
// covers: f:mremap
// mremap: shrink, grow in place or by moving, fixed target, shared file, errors.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

static const char *en(int e) {
  return e == 0 ? "0" : e == EINVAL ? "EINVAL" : e == ENOMEM ? "ENOMEM" : e == EFAULT ? "EFAULT" : "other";
}
#define OK(name, cond) printf("%s: %s\n", name, (cond) ? "yes" : "NO")
#define REMAPERR(name, ...) do { errno = 0; void *m_ = mremap(__VA_ARGS__); printf("%s: %s\n", name, m_ == MAP_FAILED ? en(errno) : "moved"); } while (0)

int main(void) {
  long P = sysconf(_SC_PAGESIZE);
  unsigned char *a = mmap(NULL, 4 * P, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  for (long i = 0; i < 4 * P; i++) a[i] = i % 253;
  unsigned char *b = mremap(a, 4 * P, 2 * P, 0);
  OK("shrink in place", b == a && b[2 * P - 1] == (2 * P - 1) % 253);
  b = mremap(b, 2 * P, 64 * P, MREMAP_MAYMOVE);
  OK("grow", b != MAP_FAILED);
  int good = 1; for (long i = 0; i < 2 * P; i++) if (b[i] != i % 253) good = 0;
  OK("grow keeps", good);
  good = 1; for (long i = 2 * P; i < 64 * P; i++) if (b[i]) good = 0;
  OK("grow zero", good);
  memset(b, 1, 64 * P);
  unsigned char *c = mremap(b, 64 * P, 1024 * P, MREMAP_MAYMOVE);
  OK("grow big", c != MAP_FAILED && c[0] == 1 && c[64 * P - 1] == 1 && c[64 * P] == 0 && c[1024 * P - 1] == 0);
  unsigned char *t = mmap(NULL, 2 * P, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  t[0] = 77; c[0] = 5;
  unsigned char *d = mremap(c, 1024 * P, 2 * P, MREMAP_MAYMOVE | MREMAP_FIXED, t);
  OK("fixed target", d == t && d[0] == 5 && d[1] == 1);
  REMAPERR("new size 0", d, 2 * P, 0, MREMAP_MAYMOVE);
  REMAPERR("unaligned old", d + 1, P, 2 * P, MREMAP_MAYMOVE);
  REMAPERR("fixed without maymove", d, 2 * P, 2 * P, MREMAP_FIXED, a);
  REMAPERR("bad flags", d, 2 * P, 4 * P, 128);
  OK("huge fails", mremap(d, 2 * P, (size_t)-1 / 2, MREMAP_MAYMOVE) == MAP_FAILED);
  OK("kept after failures", d[0] == 5 && d[1] == 1);
  munmap(d, 2 * P);
  REMAPERR("unmapped old", d, 2 * P, 4 * P, MREMAP_MAYMOVE);

  int fd = open("remap.tmp", O_RDWR | O_CREAT | O_TRUNC, 0600);
  ftruncate(fd, 8 * P);
  char mark = 'M'; pwrite(fd, &mark, 1, 5 * P);
  unsigned char *s = mmap(NULL, 2 * P, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  s[3] = 'x';
  s = mremap(s, 2 * P, 8 * P, MREMAP_MAYMOVE);
  OK("shared file grow", s != MAP_FAILED && s[3] == 'x' && s[5 * P] == 'M');
  s[6 * P] = 'N'; msync(s, 8 * P, MS_SYNC);
  char g = 0; pread(fd, &g, 1, 6 * P);
  OK("grown part writes file", g == 'N');
  munmap(s, 8 * P); close(fd); unlink("remap.tmp");
  return 0;
}
