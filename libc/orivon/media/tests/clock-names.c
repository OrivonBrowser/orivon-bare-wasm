// covers: f:clock_gettime
// The clocks a program built for Linux finds in <time.h>: those glibc names, and no other. FFTW takes CLOCK_SGI_CYCLE, when a header
// defines it, for a cycle counter, and no Linux has that clock.
#include <errno.h>
#include <stdio.h>
#include <time.h>

int main(void) {
#ifdef CLOCK_SGI_CYCLE
  puts("CLOCK_SGI_CYCLE is defined");
#else
  puts("CLOCK_SGI_CYCLE is not defined");
#endif
  struct timespec t = {0, 0};
  int r = clock_gettime(10, &t);
  printf("clock 10: %d %s\n", r, r && errno == EINVAL ? "EINVAL" : "no error");
  struct timespec a, b;
  clock_gettime(CLOCK_MONOTONIC, &a);
  for (volatile long i = 0; i < 40000000; i++) {
  }
  clock_gettime(CLOCK_MONOTONIC, &b);
  printf("monotonic moved: %s\n", b.tv_sec > a.tv_sec || b.tv_nsec > a.tv_nsec ? "yes" : "no");
  return 0;
}
