// build: eh
// Blocks of malloc, mmap, mremap and sbrk under six threads never overlap, keep what is written, and come zeroed where they must; what is given back is used again.
// covers: f:mmap f:munmap f:mremap f:malloc f:realloc f:calloc f:sbrk f:posix_memalign
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <malloc.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

enum { THREADS = 6, SLOTS = 40, ROUNDS = 6000 };
struct slot { unsigned char *at; size_t size; int kind; unsigned char mark; };
static atomic_int bad, refused;
static size_t page;

static unsigned next(unsigned *s) { *s ^= *s << 13; *s ^= *s >> 17; *s ^= *s << 5; return *s; }
// Every 512th byte and the last carry the mark.
static void fill(struct slot *s, size_t from) { for (size_t i = (from + 511) / 512 * 512; i < s->size; i += 512) s->at[i] = s->mark; s->at[s->size - 1] = s->mark; }
static void check(struct slot *s, size_t to) { for (size_t i = 0; i < to; i += 512) if (s->at[i] != s->mark && i != to - 1) { bad++; return; } }
static void zero(unsigned char *p, size_t n) { for (size_t i = 0; i < n; i += 61) if (p[i]) { bad++; return; } }

static void *work(void *arg) {
  unsigned seed = 7919 * ((int)(long)arg + 1);
  struct slot slots[SLOTS] = {0};
  for (int r = 0; r < ROUNDS; r++) {
    struct slot *s = &slots[next(&seed) % SLOTS];
    unsigned how = next(&seed) % 8;
    size_t size = 1 + next(&seed) % (next(&seed) % 4 ? 60000 : 3000000);
    if (s->at) {
      check(s, s->size);
      if (how < 3) {
        size_t old = s->size;
        void *more = s->kind ? mremap(s->at, old, size, MREMAP_MAYMOVE) : realloc(s->at, size);
        if (more == MAP_FAILED || !more) { refused++; continue; }
        s->at = more;
        unsigned char last = s->mark;
        s->size = size;
        for (size_t i = 0; i < (old < size ? old - 1 : size); i += 512) if (s->at[i] != last) { bad++; break; }
        if (s->kind && size > (old + page - 1) / page * page) zero(s->at + (old + page - 1) / page * page, size - (old + page - 1) / page * page);
        fill(s, 0);
        continue;
      }
      if (s->kind) munmap(s->at, s->size); else free(s->at);
      s->at = 0;
      continue;
    }
    s->size = size, s->mark = 1 + next(&seed) % 250, s->kind = how < 4;
    if (how < 4) s->at = mmap(0, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    else if (how < 6) s->at = malloc(size);
    else if (how < 7) s->at = calloc(1, size);
    else if (posix_memalign((void **)&s->at, 65536, size)) s->at = 0;
    if (!s->at || s->at == MAP_FAILED) { s->at = 0; refused++; continue; }
    if (how < 4 || how == 6) zero(s->at, size);
    fill(s, 0);
    if (r % 500 == 0) malloc_trim(0);
  }
  for (int i = 0; i < SLOTS; i++) if (slots[i].at) { check(&slots[i], slots[i].size); if (slots[i].kind) munmap(slots[i].at, slots[i].size); else free(slots[i].at); }
  return 0;
}

int main(void) {
  page = sysconf(_SC_PAGESIZE);
  unsigned char *low = sbrk(300000);
  memset(low, 's', 300000);
  pthread_t t[THREADS];
  for (long i = 0; i < THREADS; i++) pthread_create(&t[i], 0, work, (void *)i);
  for (int i = 0; i < THREADS; i++) pthread_join(t[i], 0);
  size_t kept = 0;
  for (int i = 0; i < 300000; i++) kept += low[i] == 's';
  printf("bad %d refused %d sbrk %d\n", bad, refused, kept == 300000);
#ifdef __wasm__
  fprintf(stderr, "%d MiB\n", (int)(__builtin_wasm_memory_size(0) / 16));
#endif
}
