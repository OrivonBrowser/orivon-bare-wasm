// A wait on a futex for a length of time, as GLib asks for it on a 32-bit Linux: by the call that takes 64-bit times,
// where there is one.
// covers: f:syscall
#include <errno.h>
#include <linux/futex.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

#ifndef SYS_futex_time64
#define SYS_futex_time64 SYS_futex
#endif

int main (void)
{
  static int word;
  struct { long long sec, nsec; } span = { 0, 200000000 };
  struct timespec before, after;
  clock_gettime(CLOCK_MONOTONIC, &before);
  long result = syscall(SYS_futex_time64, &word, FUTEX_WAIT_PRIVATE, 0, &span);
  int error = errno;
  clock_gettime(CLOCK_MONOTONIC, &after);
  long ms = (after.tv_sec - before.tv_sec) * 1000 + (after.tv_nsec - before.tv_nsec) / 1000000;
  printf("wait %ld, timed out %d, long enough %d\n", result, error == ETIMEDOUT, ms >= 190 && ms < 5000);
  printf("wake %ld\n", syscall(SYS_futex_time64, &word, FUTEX_WAKE_PRIVATE, 1));
  return 0;
}
