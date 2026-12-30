// build: eh
// limit: 90
// flags: -fno-builtin
// covers: f:mmap f:munmap
// A large map given back and taken again while small ones stay: the small ones take up the small gaps and leave the large ones
// whole, so that the large map is there again each time. An eighth of a 32-bit address space, and everything in it an eighth.
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/resource.h>
#define UNIT ((size_t)65536)

static char *map(size_t n) { char *p = mmap(0, n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); return p == MAP_FAILED ? NULL : p; }

int main(void) {
  struct rlimit limit = { (size_t)512 << 20, (size_t)512 << 20 };
  if (setrlimit(RLIMIT_AS, &limit)) return 2;
  const size_t large = (size_t)62 << 20;
  static const char *name[] = { "nothing kept", "a small one kept", "two at a time", "three at a time, a small one before and after" };
  for (int keep = 0; keep < 4; keep++) {
    char *small[120], *big[3] = { 0 };
    int i, n = 0, unclean = 0;
    for (i = 0; i < 60; i++) {
      if (keep == 3 && !(small[n++] = map(UNIT))) break;
      char *p = map(large);
      if (!p) break;
      if (p[0] || p[large / 2] || p[large - 1]) unclean++;
      p[0] = p[large / 2] = p[large - 1] = 1;
      if (keep < 2) {
        munmap(p, large);
      } else {
        char **slot = &big[keep == 2 ? 0 : i % 2];
        if (*slot) munmap(*slot, large);
        *slot = p;
      }
      if (keep && !(small[n++] = map(4 * UNIT))) break;
    }
    printf("%s: %d rounds, %d not zero\n", name[keep], i, unclean);
    for (int k = 0; k < 3; k++) if (big[k]) munmap(big[k], large);
    while (n) if (small[--n]) munmap(small[n], keep == 3 && n % 2 == 0 ? UNIT : 4 * UNIT);
  }

  // Gaps of one, two, four ... units between maps that stay, taken from the smallest on: each is filled by what fits it.
  char *gap[8], *wall[8];
  for (int i = 0; i < 8; i++) { gap[i] = map(UNIT << (7 - i)); wall[i] = map(UNIT); }
  for (int i = 0; i < 8; i++) munmap(gap[i], UNIT << (7 - i));
  int there = 0;
  for (int i = 7; i >= 0; i--) there += (gap[i] = map(UNIT << (7 - i))) != NULL;
  printf("gaps filled: %d\n", there);
  char *rest = map((size_t)400 << 20);
  printf("400 MiB beside them: %s\n", rest ? "yes" : "no");
}
