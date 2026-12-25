// clock() counted in CLOCKS_PER_SEC, as a script runtime's os.clock reads it.
// build: pic
// wasm: -lwasi-emulated-process-clocks
#include <stdio.h>
#include <time.h>

int main (void) {
  struct timespec from, now;
  clock_gettime(CLOCK_MONOTONIC, &from);
  clock_t before = clock();
  volatile unsigned long spin = 0;
  do { spin++; clock_gettime(CLOCK_MONOTONIC, &now); } while ((now.tv_sec - from.tv_sec) * 1000 + (now.tv_nsec - from.tv_nsec) / 1000000 < 300);
  double seconds = (double)(clock() - before) / CLOCKS_PER_SEC;
  printf("a third of a second of work is under two seconds: %d\n", seconds >= 0 && seconds < 2);
  printf("and not nothing: %d\n", seconds > 0.02);
  return 0;
}
