// build: eh
// limit: 200
// covers: f:mmap f:munmap f:mremap f:madvise
// Eight threads map, unmap parts, remap and discard; every page is checked against its own mark.
#define _GNU_SOURCE
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define SLOTS 24
#define ROUNDS 2500
static _Atomic int bad, failed;
static long P;
static uint32_t next(uint32_t *s) { *s ^= *s << 13; *s ^= *s >> 17; *s ^= *s << 5; return *s; }
struct m { unsigned char *p; int pages; uint64_t live; unsigned char tag; };

static int check(struct m *m) {
  for (int i = 0; i < m->pages; i++) if (m->live >> i & 1) { unsigned char *q = m->p + (size_t)i * P; if (q[0] != (unsigned char)(m->tag + i) || q[P - 1] != (unsigned char)(m->tag + i)) return 0; }
  return 1;
}
static int back(struct m *m) {
  int r = 0;
  for (int i = 0; i < m->pages; i++) if (m->live >> i & 1 && munmap(m->p + (size_t)i * P, P)) r = -1;
  return r;
}
static void mark(struct m *m, int i) { unsigned char *q = m->p + (size_t)i * P; q[0] = q[P - 1] = m->tag + i; }

static void *run(void *arg) {
  uint32_t s = 0x85ebca6bu * ((uintptr_t)arg + 1);
  struct m a[SLOTS] = {0};
  for (int r = 0; r < ROUNDS; r++) {
    struct m *m = &a[next(&s) % SLOTS];
    if (m->p && !check(m)) { bad++; m->live = 0; }
    int what = next(&s) % 8;
    if (!m->p) {
      int n = 1 + next(&s) % 48;
      unsigned char *p = mmap(NULL, (size_t)n * P, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
      if (p == MAP_FAILED) { failed++; continue; }
      for (int i = 0; i < n; i++) if (p[(size_t)i * P] || p[(size_t)i * P + P - 1]) bad++;
      m->p = p; m->pages = n; m->tag = next(&s); m->live = (n == 64 ? ~0ull : (1ull << n) - 1);
      for (int i = 0; i < n; i++) mark(m, i);
    } else if (what < 2) {
      int from = next(&s) % m->pages, n = 1 + next(&s) % (m->pages - from);
      for (int i = from; i < from + n; i++) if (m->live >> i & 1 && munmap(m->p + (size_t)i * P, P)) failed++;
      for (int i = from; i < from + n; i++) m->live &= ~(1ull << i);
      if (!m->live) m->p = NULL;
    } else if (what == 2) {
      int from = next(&s) % m->pages;
      if (m->live >> from & 1) { if (madvise(m->p + (size_t)from * P, P, MADV_DONTNEED)) failed++; if (m->p[(size_t)from * P]) bad++; mark(m, from); }
    } else if (what == 3 && m->live == (1ull << m->pages) - 1) {
      int n = 1 + next(&s) % 60;
      unsigned char *p = mremap(m->p, (size_t)m->pages * P, (size_t)n * P, MREMAP_MAYMOVE);
      if (p == MAP_FAILED) { failed++; continue; }
      int keep = n < m->pages ? n : m->pages;
      m->p = p;
      for (int i = keep; i < n; i++) if (p[(size_t)i * P] || p[(size_t)i * P + P - 1]) bad++;
      m->pages = n; m->live = (1ull << n) - 1;
      for (int i = keep; i < n; i++) mark(m, i);
    } else if (what > 5) {
      // what is left of it goes back, holes and all
      if (back(m)) failed++;
      m->p = NULL; m->live = 0;
    } else {
      void *q = malloc(1 + next(&s) % 200000);
      if (q) memset(q, 0xee, 1); free(q);
    }
  }
  for (int i = 0; i < SLOTS; i++) if (a[i].p) { if (!check(&a[i])) bad++; back(&a[i]); }
  return NULL;
}

int main(void) {
  P = sysconf(_SC_PAGESIZE);
  pthread_t t[8];
  for (int i = 0; i < 8; i++) if (pthread_create(&t[i], NULL, run, (void *)(uintptr_t)i)) return 2;
  for (int i = 0; i < 8; i++) pthread_join(t[i], NULL);
  printf("bad %d failed %d\n", (int)bad, (int)failed);
  return 0;
}
