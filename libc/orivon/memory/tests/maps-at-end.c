// build: eh
// limit: 120
// flags: -fno-builtin
// env: MALLOC_ARENA_MAX=1
// covers: f:mmap f:munmap f:malloc
// A program whose memory is all taken, or was once: many small maps between small gaps, by one thread and by eight; the very last
// page taken; and then giving back always works, whole maps and pieces out of the middle of one, and what was given back is there
// again. The limit makes the memory end at the same place on every system.
#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <unistd.h>
#define UNIT ((size_t)65536)
#define LIMIT ((size_t)1 << 30)
#define RW (PROT_READ | PROT_WRITE)

static char *map(size_t n) { char *p = mmap(0, n, RW, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); return p == MAP_FAILED ? NULL : p; }

// Where the computer itself has no memory left for the moment (Windows gives none it could not back, and other tabs take theirs), ENOMEM
// is a right answer: it is asked again for a while, and only a lasting one counts.
static char *much(size_t n, int by_malloc) {
  static int turns = 60;
  char *p;
  while (!(p = by_malloc ? malloc(n) : map(n)) && turns-- > 0) usleep(500000);
  return p;
}

// Everything there is, in pieces of `most` and then smaller ones down to one unit.
struct piece { char *at; size_t size; };
static struct piece all[20000];
static int fill(size_t most) {
  int n = 0;
  for (size_t want = most; want >= UNIT && n < 20000;) {
    char *p = map(want);
    if (p) all[n++] = (struct piece){ p, want };
    else want = want / 2 / UNIT * UNIT;
  }
  return n;
}
static int give(int n) {
  int failed = 0;
  for (int i = 0; i < n; i++) if (munmap(all[i].at, all[i].size)) failed++;
  return failed;
}

static _Atomic int refused, dirty;
static void *small(void *arg) {
  int most = (int)(intptr_t)arg;
  char **held = malloc(most * sizeof *held);
  for (int round = 0; round < 3; round++) {
    int n = 0;
    for (; n < most; n++) {
      char *p = map(3 * UNIT);
      if (!p) { refused++; break; }
      if (p[UNIT] || p[2 * UNIT - 1]) dirty++;
      p[UNIT] = p[2 * UNIT - 1] = 1;
      if (munmap(p, UNIT) || munmap(p + 2 * UNIT, UNIT)) refused++;
      held[n] = p + UNIT;
    }
    while (n) if (munmap(held[--n], UNIT)) refused++;
  }
  free(held);
  return NULL;
}

int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  // Linux has 65,530 maps at most and joins neighbours, so all of this stays below that.
  struct rlimit limit = { LIMIT, LIMIT };
  if (setrlimit(RLIMIT_AS, &limit)) return 2;

  // One map with every second unit taken out of it, while nothing else is free: at the start, with the table of maps as short as it
  // begins.
  enum { HOLES = 7000 };
  static char *got[HOLES];
  char *whole = much((size_t)900 << 20, 0);
  int n = fill(64 << 20), bad = 0, back = 0, again = 0;
  for (int i = 0; i < HOLES; i++) if (munmap(whole + (2 * i + 1) * UNIT, UNIT)) bad++;
  for (int i = 0; i < HOLES; i++) {
    back += (got[i] = map(UNIT)) != NULL;
    if (got[i] && (got[i][0] || got[i][UNIT - 1])) dirty++;
    if (got[i]) got[i][0] = got[i][UNIT - 1] = 1;
  }
  printf("%d units out of one map: %d refused, %s, %d not zero\n", HOLES, bad, back >= HOLES - 8 ? "all there again" : "not all there again", dirty);
  for (int i = 0; i < HOLES; i++) if (got[i]) munmap(got[i], UNIT);
  munmap(whole, (size_t)900 << 20);
  printf("given back: %d refused\n", give(n));

  n = fill(64 << 20);
  printf("all of it taken: %s\n", !map(UNIT) && errno == ENOMEM ? "ENOMEM" : "no");
  printf("given back: %d refused\n", give(n));

  small((void *)(intptr_t)2400);
  printf("2400 maps with gaps, three times: %d refused, %d not zero\n", refused, dirty);

  // Every number of maps the table of them may have when the last page goes.
  bad = 0;
  for (int count = 50; count < 1000; count += count < 66 ? 2 : 450) {
    static char *one[1200];
    int have = 0;
    for (; have < count && (one[have] = map(UNIT)); have++) ;
    n = fill(64 << 20);
    if (map(UNIT)) again++;
    // One of the small ones goes and comes back; a big one loses a unit out of its middle and another at its end.
    if (munmap(one[have / 2], UNIT)) bad++;
    if (!(one[have / 2] = map(UNIT))) again++;
    if (n && all[0].size >= 8 * UNIT) {
      char *middle = all[0].at + 4 * UNIT;
      if (munmap(middle, UNIT)) bad++;
      if (munmap(all[0].at + all[0].size - UNIT, UNIT)) bad++;
      char *p = map(UNIT), *q = map(UNIT);
      if (!p || !q) again++;
      if (p && munmap(p, UNIT)) bad++;
      if (q && munmap(q, UNIT)) bad++;
    }
    bad += give(n);
    for (int i = 0; i < have; i++) if (one[i] && munmap(one[i], UNIT)) bad++;
  }
  printf("with the last page taken: %d not given back, %d not there again\n", bad, again);

  refused = dirty = 0;
  pthread_t threads[8];
  pthread_attr_t little;
  pthread_attr_init(&little);
  pthread_attr_setstacksize(&little, 256 << 10);
  for (int i = 0; i < 8; i++) if (pthread_create(&threads[i], &little, small, (void *)(intptr_t)300)) return 3;
  for (int i = 0; i < 8; i++) pthread_join(threads[i], NULL);
  printf("eight threads, 300 maps each: %d refused, %d not zero\n", refused, dirty);

  char *big = much(900 << 20, 0);
  printf("900 MiB in one piece: %s\n", big ? "yes" : "no");
  if (big) munmap(big, 900 << 20);
  big = much(900 << 20, 1);
  printf("and by malloc: %s\n", big ? "yes" : "no");
  free(big);
}
