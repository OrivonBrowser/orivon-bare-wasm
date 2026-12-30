// build: eh
// limit: 200
// covers: f:malloc f:realloc
// Eight threads, a million mixed calls, every block checked against its own pattern before it goes back or moves.
#define _GNU_SOURCE
#include <malloc.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define THREADS 8
#define SLOTS 700
#define ROUNDS 130000
static _Atomic int bad, failed;

static uint32_t next(uint32_t *s) { *s ^= *s << 13; *s ^= *s >> 17; *s ^= *s << 5; return *s; }
static size_t size(uint32_t *s) {
  uint32_t r = next(s) % 1000;
  if (r < 700) return next(s) % 64 + 1;
  if (r < 950) return next(s) % 3000 + 1;
  if (r < 995) return next(s) % 70000 + 1;
  return next(s) % (1 << 20) + 1;
}
static int holds(const unsigned char *p, size_t n, unsigned char tag) {
  size_t step = n > 4096 ? 509 : 1;
  for (size_t i = 0; i < n; i += step) if (p[i] != (unsigned char)(tag + i)) return 0;
  return p[n - 1] == (unsigned char)(tag + n - 1);
}
static void paint(unsigned char *p, size_t n, unsigned char tag) { for (size_t i = 0; i < n; i++) p[i] = (unsigned char)(tag + i); }

// Blocks handed from one thread to another, freed where they were not made.
static pthread_mutex_t swap = PTHREAD_MUTEX_INITIALIZER;
static struct { unsigned char *p; size_t n; unsigned char t; } shelf[64];

static void *run(void *arg) {
  uint32_t s = 0x9e3779b9u * ((uintptr_t)arg + 1);
  struct { unsigned char *p; size_t n; unsigned char t; } *a = calloc(SLOTS, sizeof *a);
  for (int i = 0; i < ROUNDS; i++) {
    int k = next(&s) % SLOTS, what = next(&s) % 10;
    if (a[k].p && !holds(a[k].p, a[k].n, a[k].t)) bad++;
    if (!a[k].p) {
      size_t n = size(&s); unsigned char t = next(&s);
      unsigned char *p;
      if (what < 6) p = malloc(n);
      else if (what < 8) { p = calloc(n, 1); if (p) for (size_t j = 0; j < n; j++) if (p[j]) { bad++; break; } }
      else { size_t al = 16u << (next(&s) % 8); p = what == 8 ? memalign(al, n) : aligned_alloc(al, (n + al - 1) / al * al); if (p && (uintptr_t)p % al) bad++; }
      if (!p) { failed++; continue; }
      if (malloc_usable_size(p) < n) bad++;
      paint(p, n, t); a[k].p = p; a[k].n = n; a[k].t = t;
    } else if (what < 3) {
      size_t n = size(&s), keep = n < a[k].n ? n : a[k].n;
      unsigned char *p = realloc(a[k].p, n);
      if (!p) { failed++; continue; }
      for (size_t j = 0; j < keep; j += keep > 4096 ? 509 : 1) if (p[j] != (unsigned char)(a[k].t + j)) { bad++; break; }
      paint(p, n, a[k].t); a[k].p = p; a[k].n = n;
    } else if (what == 3) {
      int h = next(&s) % 64;
      pthread_mutex_lock(&swap);
      __typeof__(shelf[0]) out = shelf[h];
      shelf[h].p = a[k].p; shelf[h].n = a[k].n; shelf[h].t = a[k].t;
      pthread_mutex_unlock(&swap);
      a[k].p = out.p; a[k].n = out.n; a[k].t = out.t;
    } else { free(a[k].p); a[k].p = NULL; }
  }
  for (int k = 0; k < SLOTS; k++) if (a[k].p) { if (!holds(a[k].p, a[k].n, a[k].t)) bad++; free(a[k].p); }
  free(a);
  return NULL;
}

int main(void) {
  pthread_t th[THREADS];
  for (int round = 0; round < 2; round++) {
    for (int i = 0; i < THREADS; i++) if (pthread_create(&th[i], NULL, run, (void *)(uintptr_t)(i + round * 100))) return 2;
    for (int i = 0; i < THREADS; i++) pthread_join(th[i], NULL);
    printf("round %d: bad %d failed %d\n", round, (int)bad, (int)failed);
  }
  for (int h = 0; h < 64; h++) if (shelf[h].p) { if (!holds(shelf[h].p, shelf[h].n, shelf[h].t)) bad++; free(shelf[h].p); }
  printf("after all: bad %d\n", (int)bad);
  return 0;
}
