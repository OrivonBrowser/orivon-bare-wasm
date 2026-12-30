// build: eh
// limit: 120
// covers: f:mmap f:munmap f:malloc
// flags: -fno-builtin
// Memory given back by one kind of call can be had by another: maps, then blocks, then maps again, 2.5 GiB each time.
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

#define OK(name, cond) printf("%s: %s\n", name, (cond) ? "yes" : "NO")
#define N 40
#define SZ (64u << 20)

static int maps(void) {
  static unsigned char *p[N]; int n = 0;
  for (; n < N; n++) { p[n] = mmap(NULL, SZ, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); if (p[n] == MAP_FAILED) break; if (p[n][0] || p[n][SZ - 1]) break; p[n][0] = 1; p[n][SZ - 1] = 2; }
  int good = n;
  for (int i = 0; i < n; i++) if (munmap(p[i], SZ)) good = 0;
  return good;
}
static int blocks(size_t each) {
  static unsigned char *p[4096]; int n = 0, want = (int)(((size_t)N * SZ) / each);
  for (; n < want; n++) { p[n] = malloc(each); if (!p[n]) break; p[n][0] = 1; p[n][each - 1] = 2; }
  for (int i = 0; i < n; i++) free(p[i]);
  return n == want;
}

int main(void) {
  OK("2.5 GiB of maps", maps() == N);
  OK("then 2.5 GiB in 64 MiB blocks", blocks(SZ));
  OK("then maps again", maps() == N);
  OK("then 2.5 GiB in 1 MiB blocks", blocks(1 << 20));
  OK("then maps again", maps() == N);
  OK("then small blocks", blocks(16 << 20));
  // A hole in the middle of a big map is used again.
  unsigned char *a = mmap(NULL, 1u << 30, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  OK("1 GiB map", a != MAP_FAILED);
  int good = 1;
  for (int round = 0; round < 50 && good; round++) {
    unsigned char *mid = a + (round % 7) * (64u << 20) + (64u << 20);
    if (munmap(mid, 256u << 20)) good = 0;
    unsigned char *b = mmap(NULL, 256u << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (b == MAP_FAILED) { good = 0; break; }
    b[0] = 1;
    if (munmap(b, 256u << 20)) good = 0;
    if (mmap(mid, 256u << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) != mid) good = 0;
    if (mid[0] || mid[(256u << 20) - 1]) good = 0;
  }
  OK("50 rounds of holes", good);
  return 0;
}
