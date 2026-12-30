// build: eh
// covers: f:mmap f:munmap f:mremap f:madvise f:msync f:mincore
// limit: 90
// linux: no, a 32-bit program that uses more than 3 GiB, which this computer's compiler does not build
// Mappings above 3 GiB are the program's own memory: they behave like the ones below.
#define _GNU_SOURCE
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define OK(name, cond) printf("%s: %s\n", name, (cond) ? "yes" : "NO")
#define SZ (64u << 20)
#define MOST 80

static unsigned char *p[MOST];

static int once(void) {
  int n = 0;
  while (n < MOST) { p[n] = mmap(NULL, SZ, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); if (p[n] == MAP_FAILED) break; n++; }
  return n;
}
// Where the computer itself has no memory left for the moment (Windows gives none it could not back, and other tabs take theirs), ENOMEM
// is a right answer: it is asked again for a while, and only a lasting one counts.
static int fill(int least) {
  static int turns = 60;
  int n;
  while ((n = once()) < least && turns-- > 0) {
    while (n) munmap(p[--n], SZ);
    usleep(500000);
  }
  return n;
}

int main(void) {
  int n = fill(56);
  OK("over 3.5 GiB of maps", n >= 56 && n < 64);
  unsigned char *h = p[n - 1];
  OK("the last lies above 3 GiB", (size_t)h > 0xc0000000u);
  h[0] = 1; h[SZ - 1] = 2;
  OK("msync", msync(h, SZ, MS_SYNC) == 0);
  unsigned char vec[2] = {0, 0};
  OK("mincore", mincore(h, 2 * 65536, vec) == 0 && (vec[0] & 1));
  OK("madvise dontneed zeroes", madvise(h, SZ, MADV_DONTNEED) == 0 && h[0] == 0 && h[SZ - 1] == 0);
  h[0] = 3;
  OK("shrink in place", mremap(h, SZ, SZ / 2, 0) == h && h[0] == 3);
  unsigned char *g = mremap(h, SZ / 2, SZ, 0);
  OK("grow back into what it left", g == h && h[0] == 3 && h[SZ - 1] == 0);
  OK("unmap a part", munmap(h + 65536, 65536) == 0 && h[0] == 3);
  OK("put it back", mmap(h + 65536, 65536, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) == h + 65536 && h[65536] == 0);
  int bad = 0;
  for (int i = 0; i < n; i++) bad |= munmap(p[i], SZ);
  OK("unmap all", !bad);
  for (int round = 0; round < 3; round++) {
    int m = fill(n - 1);
    printf("round %d: as many again: %s\n", round, m >= n - 1 ? "yes" : "NO");
    for (int i = 0; i < m; i++) munmap(p[i], SZ);
  }
  return 0;
}
