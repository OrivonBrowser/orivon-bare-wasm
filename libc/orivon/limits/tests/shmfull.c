// covers: f:mmap f:munmap f:shmget f:memfd_create
// build: fork
// linux: no, the limit on shared memory is this host's own
#define _GNU_SOURCE
#include <errno.h>
#include "en.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/shm.h>
#include <sys/wait.h>
#define MB (1u << 20)
static const char *e(int bad) { return bad ? en(errno) : "ok"; }
int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  if (fork() == 0) _exit(0);
  wait(0);
  for (int round = 0; round < 3; round++) {
    static void *m[600]; int n = 0;
    while (n < 600) { void *p = mmap(0, MB, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0); if (p == MAP_FAILED) break; *(int *)p = n; m[n++] = p; }
    printf("shared MiB %d then %s\n", n, en(errno));
    static void *volatile h; h = malloc(200 * MB); printf("private still %d\n", !!h); free(h);
    void *q = mmap(0, 100 * MB, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0); printf("private map %s\n", e(q == MAP_FAILED)); if (q != MAP_FAILED) munmap(q, 100 * MB);
    int id = shmget(IPC_PRIVATE, 10 * MB, 0600); printf("shmget full %s", e(id < 0)); if (id >= 0) { char *at = shmat(id, 0, 0); printf(" shmat %s", e(at == (void *)-1)); if (at != (void *)-1) { at[10 * MB - 1] = 1; shmdt(at); } shmctl(id, IPC_RMID, 0); } puts("");
    int bad = 0; for (int i = 0; i < n; i++) bad += *(int *)m[i] != i || munmap(m[i], MB);
    printf("given back bad %d\n", bad);
    void *p = mmap(0, 100 * MB, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0); printf("after: 100 at once %s\n", e(p == MAP_FAILED)); if (p != MAP_FAILED) munmap(p, 100 * MB);
  }
  return 0;
}
