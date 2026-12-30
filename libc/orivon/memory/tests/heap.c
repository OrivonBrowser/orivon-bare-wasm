// build: eh
// flags: -fno-builtin
// native: -U_FORTIFY_SOURCE
// covers: f:malloc f:calloc f:realloc f:reallocarray f:free f:aligned_alloc f:posix_memalign f:memalign f:valloc f:malloc_usable_size
// The malloc family: what each function promises in the manual, the ordinary use, errno, and limits.
#define _GNU_SOURCE
#include <errno.h>
#include <malloc.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define OK(name, cond) printf("%s: %s\n", name, (cond) ? "yes" : "NO")
static volatile size_t big = (size_t)-1;
static int zeros(const unsigned char *p, size_t n) { for (size_t i = 0; i < n; i++) if (p[i]) return 0; return 1; }
static int same(const unsigned char *p, size_t n, unsigned char v) { for (size_t i = 0; i < n; i++) if (p[i] != v) return 0; return 1; }

int main(void) {
  void *p = malloc(0), *q = malloc(0);
  OK("malloc 0 twice gives distinct", p && q && p != q);
  free(p); free(q); free(NULL);
  int al = 1; size_t sizes[] = {1, 2, 7, 8, 9, 15, 16, 17, 31, 100, 4096, 65535, 65536, 65537, 1 << 20, 5 << 20};
  for (unsigned i = 0; i < sizeof sizes / sizeof *sizes; i++) {
    unsigned char *m = malloc(sizes[i]);
    al = al && m && (uintptr_t)m % (sizes[i] >= 16 ? 16 : 8) == 0 && malloc_usable_size(m) >= sizes[i];
    if (m) memset(m, 0xab, malloc_usable_size(m));
    free(m);
  }
  OK("malloc aligned and usable", al);
  OK("usable size of NULL is 0", malloc_usable_size(NULL) == 0);
  for (unsigned i = 0; i < sizeof sizes / sizeof *sizes; i++) {
    unsigned char *m = calloc(sizes[i], 1);
    if (!m || !zeros(m, sizes[i])) { printf("calloc not zero at %zu\n", sizes[i]); return 1; }
    memset(m, 0xff, sizes[i]); free(m);
    m = calloc(1, sizes[i]);
    if (!m || !zeros(m, sizes[i])) { printf("calloc reuse not zero at %zu\n", sizes[i]); return 1; }
    memset(m, 0xff, sizes[i]); free(m);
  }
  puts("calloc zero after reuse: yes");
  errno = 0; OK("malloc huge", !malloc(big) && errno == ENOMEM);
  errno = 0; OK("calloc overflow", !calloc(big / 2, 4) && errno == ENOMEM);
  errno = 0; OK("calloc 65536x65536", !calloc(big / 65536, 65537 * 2) && errno == ENOMEM);
  p = calloc(0, 100); OK("calloc 0 members", p != NULL); free(p);
  unsigned char *r = realloc(NULL, 100);
  OK("realloc NULL", r != NULL);
  memset(r, 1, 100);
  r = realloc(r, 100000);
  OK("realloc grow keeps", r && same(r, 100, 1));
  r = realloc(r, 10);
  OK("realloc shrink keeps", r && same(r, 10, 1));
  errno = 0; void *n = realloc(r, big);
  OK("realloc huge fails", !n && errno == ENOMEM);
  OK("realloc failure keeps block", same(r, 10, 1));
  unsigned char *z = realloc(r, 0);
  free(z); // what realloc(p, 0) answers differs between C libraries
  unsigned char *a = reallocarray(NULL, 10, 30);
  OK("reallocarray", a != NULL);
  memset(a, 7, 300);
  errno = 0; OK("reallocarray overflow", !reallocarray(a, big / 2, 3) && errno == ENOMEM && same(a, 300, 7));
  a = reallocarray(a, 100, 30);
  OK("reallocarray grow", a && same(a, 300, 7));
  free(a);
  // Alignment functions.
  int good = 1;
  for (size_t al2 = 8; al2 <= (1 << 20); al2 *= 2) {
    void *m = NULL; int e = posix_memalign(&m, al2, 100);
    if (e || (uintptr_t)m % al2) good = 0; else memset(m, 1, 100);
    free(m);
    m = aligned_alloc(al2, al2 * 3); if (!m || (uintptr_t)m % al2) good = 0; else memset(m, 2, al2 * 3); free(m);
    m = memalign(al2, 5); if (!m || (uintptr_t)m % al2) good = 0; free(m);
  }
  OK("posix_memalign, aligned_alloc, memalign align", good);
  void *m = (void *)1;
  OK("posix_memalign not power of two", posix_memalign(&m, 3 * sizeof(void *), 10) == EINVAL);
  OK("posix_memalign too small", posix_memalign(&m, 2, 10) == EINVAL);
  OK("posix_memalign zero alignment", posix_memalign(&m, 0, 10) == EINVAL);
  errno = 0; OK("posix_memalign huge", posix_memalign(&m, 64, big - 100) == ENOMEM);
  OK("posix_memalign leaves pointer on error", m == (void *)1);
  errno = 0; OK("aligned_alloc huge", !aligned_alloc(64, big - 63) && errno == ENOMEM);
  errno = 0; OK("memalign huge", !memalign(64, big - 100) && errno == ENOMEM);
  p = valloc(10); OK("valloc page aligned", p && (uintptr_t)p % sysconf(_SC_PAGESIZE) == 0); free(p);
  p = pvalloc(10); OK("pvalloc whole page", p && (uintptr_t)p % sysconf(_SC_PAGESIZE) == 0 && malloc_usable_size(p) >= (size_t)sysconf(_SC_PAGESIZE)); free(p);
  // Free memory is used again: without it this would spread over gigabytes.
  uintptr_t lo = UINTPTR_MAX, hi = 0; int got = 1;
  for (int i = 0; i < 1000; i++) {
    char *m2 = malloc(8 << 20); if (!m2) { got = 0; break; }
    if (i < 10) { m2[0] = 1; free(m2); continue; } m2[0] = 1; m2[(8 << 20) - 1] = 1;
    if ((uintptr_t)m2 < lo) lo = (uintptr_t)m2; if ((uintptr_t)m2 > hi) hi = (uintptr_t)m2; free(m2);
  }
  OK("free makes memory usable again", got && hi - lo < ((uintptr_t)1 << 30));
  // errno untouched by success and free.
  errno = 1234; p = malloc(100); free(p); OK("success and free keep errno", errno == 1234);
  return 0;
}
