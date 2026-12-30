// build: fork
// limit: 200
// covers: f:malloc f:mmap
// fork while other threads allocate and map: the child can do both, every time.
#define _GNU_SOURCE
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

static atomic_int stop;
static void *churn(void *a) {
  while (!stop) {
    void *p = malloc(100 + rand() % 70000); if (p) memset(p, 1, 100); free(p);
    void *m = mmap(NULL, 65536, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (m != MAP_FAILED) { *(char *)m = 1; munmap(m, 65536); }
  }
  return a;
}

int main(void) {
  pthread_t t[4];
  for (int i = 0; i < 4; i++) pthread_create(&t[i], NULL, churn, NULL);
  int good = 0;
  for (int r = 0; r < 40; r++) {
    pid_t p = fork();
    if (p == 0) {
      alarm(20);
      for (int i = 0; i < 100; i++) { char *q = malloc(5000 + i); if (!q) _exit(1); q[0] = 1; free(q); }
      void *m = mmap(NULL, 1 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
      _exit(m == MAP_FAILED ? 2 : 0);
    }
    int s; if (p > 0 && waitpid(p, &s, 0) == p && WIFEXITED(s) && !WEXITSTATUS(s)) good++;
  }
  stop = 1;
  for (int i = 0; i < 4; i++) pthread_join(t[i], NULL);
  printf("children that could allocate: %d of 40\n", good);
  return 0;
}
