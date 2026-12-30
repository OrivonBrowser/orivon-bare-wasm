// build: eh
// limit: 90
// covers: f:malloc f:sbrk
// Memory grows while other threads read and write it: what they hold stays, and new memory is theirs at once.
#define _GNU_SOURCE
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>

// Where the computer itself has no memory left for the moment (Windows gives none it could not back, and other tabs take theirs), ENOMEM
// is a right answer: it is asked again for a while, and only a lasting one counts.
static int turns = 300;
#define PATIENT(ask) ({ void *it; while (((it = (ask)) == NULL || it == (void *)-1) && turns-- > 0) usleep(100000); it; })
#define OK(name, cond) printf("%s: %s\n", name, (cond) ? "yes" : "NO")
static atomic_int stop, bad;
static unsigned char *_Atomic fresh;
static atomic_int seen;

static void *reader(void *a) {
  unsigned char *mine = malloc(100000);
  memset(mine, (int)(intptr_t)a, 100000);
  while (!stop) {
    for (int i = 0; i < 100000; i += 997) if (mine[i] != (unsigned char)(intptr_t)a) bad++;
    mine[(rand() % 100000)] = (intptr_t)a;
    // memory made by the main thread after this thread started
    unsigned char *f = fresh;
    if (f) { if (f[0] != 1 || f[(8 << 20) - 1] != 2) bad++; else seen++; f[100 + (intptr_t)a] = (intptr_t)a; }
  }
  free(mine);
  return NULL;
}

int main(void) {
  pthread_t t[6];
  for (int i = 0; i < 6; i++) pthread_create(&t[i], NULL, reader, (void *)(intptr_t)(i + 1));
  unsigned char *keep[120];
  for (int n = 0; n < 120; n++) {
    unsigned char *p = n % 3 == 0 ? PATIENT(mmap(NULL, 8 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0))
                     : n % 3 == 1 ? PATIENT(malloc(8 << 20)) : PATIENT(sbrk(8 << 20));
    if (!p || p == (void *)-1) { bad++; break; }
    p[0] = 1; p[(8 << 20) - 1] = 2; keep[n] = p; fresh = p;
    usleep(2000);
  }
  int all = 0;
  // On a busy computer a thread may have to wait for its turn.
  for (int waits = 0; !all && waits < 200; waits++) {
    usleep(50000);
    all = 1; for (int i = 1; i <= 6; i++) all = all && ((volatile unsigned char *)keep[119])[100 + i] == i;
  }
  stop = 1;
  for (int i = 0; i < 6; i++) pthread_join(t[i], NULL);
  OK("every thread wrote the newest block", all);
  OK("readers saw the new memory", seen > 0);
  OK("nothing lost", bad == 0);
  return 0;
}
