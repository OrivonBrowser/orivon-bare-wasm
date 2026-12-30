// covers: l:28 w:thread-spawn f:pthread_create f:pthread_join f:pthread_detach
// limit: 400
// linux: no, Linux's own limit on threads is far higher; a tab has room for fewer than 512 on a computer of 16 GB
#define _GNU_SOURCE
#include <errno.h>
#include "en.h"
#include <pthread.h>
#include <semaphore.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static sem_t go, up;
static void *waiter(void *a) { sem_post(&up); sem_wait(&go); return a; }
static void *quick(void *a) { return a; }
static pthread_t t[2000];
int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  sem_init(&go, 0, 0); sem_init(&up, 0, 0);
  pthread_attr_t small; pthread_attr_init(&small); pthread_attr_setstacksize(&small, 65536);
  for (int round = 0; round < 3; round++) {
    int n = 0, r = 0; while (n < 2000 && !(r = pthread_create(&t[n], &small, waiter, (void *)(long)n))) n++;
    printf("%s threads then %s\n", n >= 300 && n <= 511 ? "300 to 511" : "another number of", r ? en(r) : "no limit");
    for (int i = 0; i < n; i++) sem_wait(&up);
    printf("all running\n");
    for (int i = 0; i < n; i++) sem_post(&go);
    int bad = 0; for (int i = 0; i < n; i++) { void *v; bad += pthread_join(t[i], &v) || v != (void *)(long)i; }
    printf("joined bad %d\n", bad);
    r = pthread_create(&t[0], 0, quick, 0); printf("after %d\n", r); if (!r) pthread_join(t[0], 0);
  }
  int fail = 0; for (int i = 0; i < 20000; i++) { pthread_t x; int r = pthread_create(&x, 0, quick, (void *)(long)i); if (r) { fail++; break; } void *v; pthread_join(x, &v); fail += v != (void *)(long)i; }
  printf("20000 made and joined, bad %d\n", fail);
  pthread_attr_t d; pthread_attr_init(&d); pthread_attr_setdetachstate(&d, 1);
  int made = 0; for (int i = 0; i < 5000; i++) { pthread_t x; int r, k = 0; while ((r = pthread_create(&x, &d, quick, 0)) == EAGAIN && k++ < 1000) usleep(1000); if (r) { printf("detached %d: %s\n", i, en(r)); break; } made++; }
  printf("detached %d\n", made);
  return 0;
}
