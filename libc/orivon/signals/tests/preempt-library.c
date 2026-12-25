// env: ORIVON_PREEMPT=1
// A handler that prints and allocates while the program does the same in a loop: it must never run inside the library's
// own locks, where it would deadlock or corrupt what it came in on.
// linux: no, glibc does not allow malloc or stdio in a handler and aborts; this library keeps them whole.
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>

static volatile sig_atomic_t hits;
static FILE *out;

static void on(int s) {
  char *p = malloc(3000);
  memset(p, 1, 3000);
  fprintf(out, "h%d\n", p[5]);
  free(p);
  hits++;
}

int main(void) {
  out = fopen("/dev/null", "w");
  signal(SIGALRM, on);
  struct itimerval it = {{0, 1000}, {0, 1000}}, none = {0};
  setitimer(ITIMER_REAL, &it, 0);
  unsigned long sum = 0, rounds = 0;
  while (hits < 300 || rounds < 2000) {
    char *keep[16];
    for (int i = 0; i < 16; i++) { keep[i] = malloc(16 + i * 200); keep[i][0] = i; }
    fprintf(out, "%lu %s\n", rounds, "abcdefghijklmnopqrstuvwxyz");
    for (int i = 0; i < 16; i++) { sum += keep[i][0]; free(keep[i]); }
    rounds++;
  }
  setitimer(ITIMER_REAL, &none, 0);
  printf("handlers ran %d, sum right %d\n", hits >= 300, sum == rounds * 120);
  return 0;
}
