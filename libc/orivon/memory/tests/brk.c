// build: eh
// covers: f:brk f:sbrk
// brk and sbrk: the break moves, grown memory is zero and usable, errors leave it where it was.
#define _GNU_SOURCE
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define OK(name, cond) printf("%s: %s\n", name, (cond) ? "yes" : "NO")

int main(void) {
  static char out[4096];
  setvbuf(stdout, out, _IOLBF, sizeof out);
  unsigned char *a = sbrk(0);
  OK("sbrk 0", a != (void *)-1 && sbrk(0) == a);
  unsigned char *b = sbrk(100000);
  OK("sbrk grows", b == a);
  OK("break moved", (unsigned char *)sbrk(0) >= b + 100000);
  int z = 1; for (int i = 0; i < 100000; i++) if (b[i]) z = 0;
  OK("new memory zero", z);
  memset(b, 3, 100000);
  void *m = malloc(1 << 20); memset(m, 9, 1 << 20);
  int kept = 1; for (int i = 0; i < 100000; i++) if (b[i] != 3) kept = 0;
  OK("malloc leaves sbrk memory", kept);
  free(m);
  unsigned char *c = sbrk(0);
  int r = brk(c + 8192);
  OK("brk grows", r == 0 && (unsigned char *)sbrk(0) >= c + 8192);
  c[8191] = 1; OK("brk memory usable", c[8191] == 1);
  r = brk(c);
  OK("brk shrinks back", r == 0 && sbrk(0) == (void *)c);
  unsigned char *d = sbrk(4096);
  OK("after shrink same start", d == c);
  unsigned char *s = sbrk(-4096);
  OK("sbrk negative returns old break", s == c + 4096 && sbrk(0) == (void *)c);
  errno = 0; r = brk((void *)(UINTPTR_MAX - 0xffffu));
  OK("brk too big", r == -1 && errno == ENOMEM);
  OK("break unchanged after failures", sbrk(0) == (void *)c);
  return 0;
}
