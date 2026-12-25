// A 32-bit Linux has a second number for each call that takes a time, for 64-bit seconds. A program that names it gets
// the same answer as by the first: the structures here have 64-bit seconds under both.
#define _GNU_SOURCE
#include <stdio.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

#ifdef __wasm__
#define GETTIME 403
#define NANOSLEEP 407
#else
#define GETTIME SYS_clock_gettime
#define NANOSLEEP SYS_clock_nanosleep
#endif

int main(void) {
  struct timespec first = { 0, 0 }, then = { 0, 0 }, wait = { 0, 20000000 };
  long a = syscall(GETTIME, CLOCK_MONOTONIC, &first);
  long slept = syscall(NANOSLEEP, CLOCK_MONOTONIC, 0, &wait, 0);
  long b = syscall(GETTIME, CLOCK_MONOTONIC, &then);
  long long passed = (then.tv_sec - first.tv_sec) * 1000000000LL + then.tv_nsec - first.tv_nsec;
  printf("read %ld %ld, slept %ld, at least as long as asked: %d\n", a, b, slept, passed >= 20000000);
  return 0;
}
