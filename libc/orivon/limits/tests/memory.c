// covers: l:5 l:6 b:46 f:malloc f:calloc f:realloc f:mmap f:shm_open f:shmget
// limit: 200
// linux: no, a 32-bit program has less memory than this Linux gives a process
#define _GNU_SOURCE
#include <errno.h>
#include "en.h"
#include <fcntl.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/shm.h>
#define MB (1u << 20)
static const char *e(int bad) { return bad ? en(errno) : "ok"; }
static void *volatile v;
static void touch(char *p, size_t n) { for (size_t i = 0; i < n; i += 4096) p[i] = i >> 12; }
static int held(char *p, size_t n) { for (size_t i = 0; i < n; i += 4096) if (p[i] != (char)(i >> 12)) return 0; return 1; }
int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  errno = 0; v = malloc(SIZE_MAX); printf("max %s %s\n", v ? "got" : "null", e(!v));
  errno = 0; v = malloc(0x80000000u); printf("2G %s %s\n", v ? "got" : "null", e(!v)); free(v);
  errno = 0; v = calloc(65536, 65536); printf("calloc overflow %s %s\n", v ? "got" : "null", e(!v));
  errno = 0; v = mmap(0, 0, PROT_READ, MAP_PRIVATE | MAP_ANON, -1, 0); printf("mmap 0 %s\n", e(v == MAP_FAILED));
  errno = 0; v = mmap(0, 0xfffff000u, PROT_READ, MAP_PRIVATE | MAP_ANON, -1, 0); printf("mmap max %s\n", e(v == MAP_FAILED));
  for (int round = 0; round < 3; round++) {
    char *a = malloc(1900u * MB); if (!a) { printf("1900 no\n"); break; }
    touch(a, 1900u * MB);
    char *b = malloc(1100u * MB); if (b) touch(b, 1100u * MB);
    printf("1900+1100 %d held %d %d\n", !!b, held(a, 1900u * MB), b && held(b, 1100u * MB));
    errno = 0; v = malloc(1500u * MB); printf("third %s %s\n", v ? "got" : "null", e(!v)); free(v);
    v = malloc(1000); printf("small after refusal %d\n", !!v); free(v);
    free(b); free(a);
  }
  /* many small ones until refused, then all given back, three times */
  for (int round = 0; round < 3; round++) {
    void **head = 0; long n = 0; void **x;
    while ((x = malloc(65536))) { *x = head; head = x; n++; }
    int err = errno;
    printf("64k blocks over 30000 %d under 66000 %d then %s\n", n > 30000, n < 66000, en(err));
    while (head) { x = *head; free(head); head = x; }
  }
  char *a = malloc(100 * MB); memset(a, 7, 100 * MB); a = realloc(a, 1500u * MB); printf("realloc 1500 %d kept %d\n", !!a, a && a[100 * MB - 1] == 7);
  errno = 0; char *z = realloc(a, 0x90000000u); printf("realloc too big %d %s old %d\n", !z, e(!z), a[0] == 7); free(a);
  /* shared memory: 100 MiB of each kind */
  for (int round = 0; round < 3; round++) {
    char *s = mmap(0, 100 * MB, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0); printf("shared 100M %s\n", e(s == MAP_FAILED)); if (s != MAP_FAILED) { touch(s, 100 * MB); munmap(s, 100 * MB); }
    int id = shmget(IPC_PRIVATE, 100 * MB, 0600); printf("shmget 100M %s", e(id < 0)); if (id >= 0) { char *m = shmat(id, 0, 0); printf(" at %s", e(m == (void *)-1)); if (m != (void *)-1) { touch(m, 100 * MB); shmdt(m); } shmctl(id, IPC_RMID, 0); } puts("");
    int f = shm_open("/limshm", O_CREAT | O_RDWR, 0600); printf("shm_open %s trunc %s", e(f < 0), e(ftruncate(f, 100 * MB))); char *m = mmap(0, 100 * MB, PROT_READ | PROT_WRITE, MAP_SHARED, f, 0); printf(" map %s\n", e(m == MAP_FAILED)); if (m != MAP_FAILED) { touch(m, 100 * MB); printf("held %d\n", held(m, 100 * MB)); munmap(m, 100 * MB); } close(f); shm_unlink("/limshm");
  }
  return 0;
}
