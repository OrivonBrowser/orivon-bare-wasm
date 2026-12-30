// build: fork
// flags: -fno-builtin
// limit: 200
// env: MALLOC_ARENA_MAX=1
// covers: f:malloc f:free f:realloc f:calloc f:mmap f:munmap f:mremap f:fork
// Memory that runs out, and a program that goes on: eight threads allocate until each is refused, give everything back and find it
// again; blocks of 1 GiB grow; what mmap had is there for malloc, malloc's for mmap and both for sbrk; and all of it while the
// program forks. The limit makes it run out at the same place on every system.
#define _GNU_SOURCE
#include <errno.h>
#include <malloc.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
#define MB ((size_t)1 << 20)
#define RW (PROT_READ | PROT_WRITE)
#define THREADS 8

static pthread_barrier_t gate;
static _Atomic int wrong, refused, other_errno;
static _Atomic size_t most[2];

struct held { struct held *next; size_t size; int mapped; };
static unsigned next(unsigned *seed) { return *seed = *seed * 1103515245u + 12345u, *seed >> 12; }
// The first and last bytes say whose block it is.
static void mark(struct held *h, int who) { ((unsigned char *)h)[sizeof *h] = who; ((unsigned char *)h)[h->size - 1] = who; }
static int marked(struct held *h, int who) { return ((unsigned char *)h)[sizeof *h] == who && ((unsigned char *)h)[h->size - 1] == who; }

static void *fill(void *arg) {
  int who = (int)(intptr_t)arg + 1;
  unsigned seed = who * 7919u;
  static const size_t sizes[] = { 40, 700, 9000, 70000, 300000, 2 * MB, 9 * MB };
  for (int round = 0; round < 2; round++) {
    struct held *all = NULL;
    size_t sum = 0;
    pthread_barrier_wait(&gate);
    for (;;) {
      size_t size = sizes[next(&seed) % 7] + next(&seed) % 100;
      int mapped = size > 60000 && next(&seed) % 2;
      struct held *h = mapped ? mmap(0, size, RW, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0) : next(&seed) % 2 ? malloc(size) : calloc(1, size);
      if (!h || h == MAP_FAILED) { if (errno != ENOMEM) other_errno++; refused++; break; }
      if (mapped && (((char *)h)[9] || ((char *)h)[size - 1])) wrong++;
      *h = (struct held){ all, size, mapped };
      mark(h, who);
      all = h;
      sum += size;
      // Some are given back or grown on the way, so that what is free lies in pieces.
      if (next(&seed) % 5 == 0 && all->next) {
        struct held *gone = all->next;
        if (!marked(gone, who)) wrong++;
        all->next = gone->next;
        sum -= gone->size;
        if (gone->mapped) munmap(gone, gone->size); else free(gone);
      } else if (!mapped && next(&seed) % 7 == 0) {
        struct held *more = realloc(all, size * 2);
        if (!more) { refused++; break; }
        if (!marked(more, who)) wrong++;
        more->size = size * 2;
        mark(more, who);
        all = more;
        sum += size;
      }
    }
    most[round] += sum;
    pthread_barrier_wait(&gate);
    while (all) {
      struct held *h = all;
      all = h->next;
      if (!marked(h, who)) wrong++;
      if (h->mapped) munmap(h, h->size); else free(h);
    }
    pthread_barrier_wait(&gate);
  }
  return NULL;
}

static _Atomic int over;
static void *churn(void *arg) {
  unsigned seed = 1 + (int)(intptr_t)arg;
  while (!over) {
    size_t size = 1000 + next(&seed) % (3 * MB);
    unsigned char *p = malloc(size), *q = mmap(0, size, RW, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (!p || q == MAP_FAILED || q[0] || q[size - 1]) { wrong++; break; }
    memset(p, 5, size); memset(q, 6, size);
    if (p[size / 2] != 5 || q[size / 2] != 6) wrong++;
    free(p); munmap(q, size);
  }
  return NULL;
}

static int in_child(int (*work)(void)) {
  fflush(stdout);
  int status = 0;
  pid_t pid = fork();
  if (!pid) _exit(work());
  if (pid < 0 || waitpid(pid, &status, 0) != pid) return -1;
  return WIFEXITED(status) ? WEXITSTATUS(status) : 1000 + WTERMSIG(status);
}

static int threads_fill(void) {
  struct rlimit limit = { 700 * MB, 700 * MB };
  setrlimit(RLIMIT_AS, &limit);
  pthread_t t[THREADS];
  pthread_barrier_init(&gate, 0, THREADS);
  pthread_attr_t small;
  pthread_attr_init(&small);
  pthread_attr_setstacksize(&small, 256 << 10);
  for (int i = 0; i < THREADS; i++) if (pthread_create(t + i, &small, fill, (void *)(intptr_t)i)) return 90;
  for (int i = 0; i < THREADS; i++) pthread_join(t[i], 0);
  printf("refused %d times, another errno %d, wrong %d\n", refused, other_errno, wrong);
  printf("each time most of it was had: %d %d\n", most[0] > 350 * MB, most[1] > 350 * MB);
  // Nothing is held any more: one large block, one large mapping. An allocator may keep one page, which lies anywhere.
  malloc_trim(0);
  void *block = malloc(300 * MB);
  printf("one large block then: %d\n", block != NULL);
  free(block);
  void *map = mmap(0, 300 * MB, RW, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  printf("one large mapping: %d\n", map != MAP_FAILED);
  if (map != MAP_FAILED) munmap(map, 300 * MB);
  block = malloc(300 * MB);
  printf("and the block again: %d\n", block != NULL);
  fflush(stdout);
  return 0;
}

static int large(void) {
  size_t giga = 1024 * MB;
  char *p = malloc(giga);
  if (!p) return 1;
  p[0] = 'a'; p[giga - 1] = 'z';
  char *more = realloc(p, giga + 300 * MB);
  printf("a block of 1 GiB grown: %d\n", more && more[0] == 'a' && more[giga - 1] == 'z');
  p = more ? more : p;
  more = realloc(p, 10 * MB);
  printf("made small: %d\n", more && more[0] == 'a');
  char *second = malloc(giga + 700 * MB);
  printf("what it left is there: %d\n", second != NULL);
  free(second); free(more);
  char *m = mmap(0, giga, RW, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  if (m == MAP_FAILED) return 2;
  m[0] = 'm'; m[giga - 1] = 'n';
  char *n = mremap(m, giga, giga + 500 * MB, MREMAP_MAYMOVE);
  printf("a mapping of 1 GiB grown: %d\n", n != MAP_FAILED && n[0] == 'm' && n[giga - 1] == 'n' && !n[giga] && !n[giga + 500 * MB - 1]);
  if (n != MAP_FAILED) m = mremap(n, giga + 500 * MB, 64 << 10, 0);
  printf("and cut: %d\n", m == n && m[0] == 'm');
  void *brk = sbrk(0);
  void *got = sbrk(64 * MB);
  printf("the break beside them: %d\n", got == brk && !((char *)got)[64 * MB - 1]);
  errno = 0;
  more = realloc(p = malloc(10), (size_t)-1 / 2 + 2);
  printf("too much: %d %d\n", !more, errno == ENOMEM);
  fflush(stdout);
  return 0;
}

static int forks(void) {
  pthread_t t[4];
  for (int i = 0; i < 4; i++) pthread_create(t + i, 0, churn, (void *)(intptr_t)i);
  int good = 0;
  for (int i = 0; i < 12; i++) {
    pid_t pid = fork();
    if (!pid) {
      char *p = malloc(5 * MB), *q = mmap(0, 5 * MB, RW, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
      void *b = sbrk(100000);
      if (!p || q == MAP_FAILED || b == (void *)-1 || q[0] || q[5 * MB - 1]) _exit(1);
      memset(p, 1, 5 * MB); memset(q, 2, 5 * MB); memset(b, 3, 100000);
      _exit(p[4 * MB] == 1 && q[4 * MB] == 2 ? 0 : 2);
    }
    int status = -1;
    if (pid > 0 && waitpid(pid, &status, 0) == pid && status == 0) good++;
  }
  over = 1;
  for (int i = 0; i < 4; i++) pthread_join(t[i], 0);
  printf("forks beside threads that allocate: %d of 12, wrong %d\n", good, wrong);
  fflush(stdout);
  return 0;
}

int main(void) {
  printf("ended %d\n", in_child(threads_fill));
  printf("ended %d\n", in_child(large));
  printf("ended %d\n", in_child(forks));
  return 0;
}
