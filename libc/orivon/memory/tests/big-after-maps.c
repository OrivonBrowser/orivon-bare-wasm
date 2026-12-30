// build: eh
// limit: 90
// covers: f:malloc
// flags: -fno-builtin
// 2.5 GiB mapped and unmapped, then as much in blocks and freed: one block of 2000 MiB can still be had, as on Linux.
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>

// Where the computer itself has no memory left for the moment (Windows gives none it could not back, and other tabs take theirs), ENOMEM
// is a right answer: it is asked again for a while, and only a lasting one counts.
static int turns = 300;
#define PATIENT(ask) ({ void *it; while (((it = (ask)) == NULL || it == MAP_FAILED) && turns-- > 0) usleep(100000); it; })

#define N 40
#define SZ (64u << 20)

int main(void) {
  static void *p[N];
  for (int i = 0; i < N; i++) if ((p[i] = PATIENT(mmap(NULL, SZ, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0))) == MAP_FAILED) return 2;
  for (int i = 0; i < N; i++) munmap(p[i], SZ);
  for (int i = 0; i < N; i++) if (!(p[i] = PATIENT(malloc(SZ)))) return 3;
  for (int i = 0; i < N; i++) free(p[i]);
  void *big = PATIENT(malloc(2000u << 20));
  printf("one 2000 MiB block: %s\n", big ? "yes" : "NO");
  free(big);
  return 0;
}
