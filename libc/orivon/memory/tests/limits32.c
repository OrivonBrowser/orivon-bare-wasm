// build: eh
// flags: -fno-builtin
// covers: b:46 b:47 b:48 b:49 l:5 l:6 l:7 l:8
// linux: no, the sizes and limits of a 32-bit program, which this computer's compiler does not build
// What the table says of 32-bit memory, held to the letter.
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define OK(name, cond) printf("%s: %s\n", name, (cond) ? "yes" : "NO")
static volatile int *nothing;

static int filled(unsigned char *p, size_t n, unsigned char v) {
  for (size_t i = 0; i < n; i += 4096) if (p[i] != v) return 0;
  return p[n - 1] == v;
}
static void fill(unsigned char *p, size_t n, unsigned char v) {
  for (size_t i = 0; i < n; i += 4096) p[i] = v;
  p[n - 1] = v;
}

int main(void) {
  OK("pointer has 4 bytes", sizeof(void *) == 4);
  OK("long has 4 bytes", sizeof(long) == 4 && sizeof(size_t) == 4);
  OK("long long has 8", sizeof(long long) == 8);
  int x = *nothing;
  printf("reading a null pointer goes on: yes %d\n", x == 0);
  errno = 0; void *p = malloc((size_t)1 << 31);
  OK("2 GiB in one block is refused", !p && errno == ENOMEM);
  errno = 0; p = malloc(0xffffffffu);
  OK("4 GiB - 1 refused", !p && errno == ENOMEM);
  unsigned char *a = malloc(0x7ff00000u);
  OK("just under 2 GiB in one block", a != NULL);
  if (a) { fill(a, 0x7ff00000u, 0x11); OK("usable to its end", filled(a, 0x7ff00000u, 0x11)); free(a); }
  unsigned char *q = malloc(1536u << 20), *r = q ? malloc(1536u << 20) : NULL;
  OK("3 GiB in two blocks", q && r);
  if (q && r) { fill(q, 1536u << 20, 0x22); fill(r, 1536u << 20, 0x33); OK("both hold", filled(q, 1536u << 20, 0x22) && filled(r, 1536u << 20, 0x33)); }
  free(q); free(r);
  // As much as there is, in pieces of 64 MiB: between 3.5 and 4 GiB, then ENOMEM, and freed it can be had again.
  static unsigned char *b[80];
  int n = 0;
  errno = 0;
  while (n < 80 && (b[n] = malloc(64u << 20))) { b[n][0] = n; b[n][(64u << 20) - 1] = n; n++; }
  OK("ends with ENOMEM", n < 80 && errno == ENOMEM);
  OK("over 3.5 GiB, under 4", n >= 56 && n < 64);
  int good = 1; for (int i = 0; i < n; i++) good = good && b[i][0] == (unsigned char)i && b[i][(64u << 20) - 1] == (unsigned char)i;
  OK("every piece holds", good);
  for (int i = 0; i < n; i++) free(b[i]);
  int m = 0; while (m < 80 && (b[m] = malloc(64u << 20))) m++;
  OK("all of it again after free", m >= n - 1);
  for (int i = 0; i < m; i++) free(b[i]);
  p = malloc(100); OK("small still works", p != NULL); free(p);
  return 0;
}
