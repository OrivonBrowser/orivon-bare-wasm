// What a language runtime asks of time: a zone name it put in struct tm itself, and a thread's processor clock.
// covers: f:pthread_getcpuclockid f:pthread_self
#define _GNU_SOURCE
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

int main (void) {
  static char own[] = "XYZ";
  struct tm when = { .tm_year = 124, .tm_mday = 1 };
  when.tm_zone = own;
  char out[32];
  size_t length = strftime(out, sizeof out, "%Z", &when);
  printf("a zone of the program's own: %zu %s\n", length, out);

  clockid_t clock;
  struct timespec first, second;
  printf("its own clock: %d\n", pthread_getcpuclockid(pthread_self(), &clock));
  printf("not the calling thread's constant: %d\n", clock != CLOCK_THREAD_CPUTIME_ID);
  int ok = clock_gettime(clock, &first) == 0 && clock_gettime(clock, &second) == 0;
  printf("it reads and does not go back: %d\n", ok && (second.tv_sec > first.tv_sec || (second.tv_sec == first.tv_sec && second.tv_nsec >= first.tv_nsec)));
  return 0;
}
