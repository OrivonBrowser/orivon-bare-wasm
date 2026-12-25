// glibc functions added for programs that import them.
#define _GNU_SOURCE
#include <netdb.h>
#include <printf.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

int main(void) {
  const char *text = "abc";
  printf("rawmemchr %d\n", (int)((char *)rawmemchr(text, 'c') - text));
  char *real = canonicalize_file_name("/tmp/.");
  printf("canonicalize %s\n", real ? real : "none");
  printf("rpmatch %d %d %d\n", rpmatch("yes"), rpmatch("No"), rpmatch("maybe"));
  printf("innetgr %d\n", innetgr("nobody", "host", "user", 0));
  struct protoent entry, *found = 0;
  char buffer[256];
  int error = getprotobyname_r("udp", &entry, buffer, sizeof buffer, &found);
  printf("getprotobyname_r %d %d\n", error, found ? found->p_proto : -1);
  error = getprotobynumber_r(6, &entry, buffer, sizeof buffer, &found);
  printf("getprotobynumber_r %d %s\n", error, found ? found->p_name : "none");
  error = getprotobyname_r("no-such-protocol", &entry, buffer, sizeof buffer, &found);
  printf("unknown %d %d\n", error, found == 0);
  printf("too small %d\n", getprotobyname_r("udp", &entry, buffer, 2, &found) != 0);
  static const char *formats[] = {
    "%d %s %c %p", "%ld %lld %zu %hhd %hd %jx", "%f %Lf %e %-08.3g", "%*.*s %%", "%2$s %1$d", "%ls %lc %n", "plain",
  };
  for (unsigned i = 0; i < sizeof formats / sizeof *formats; i++) {
    int types[8] = { 0 };
    size_t n = parse_printf_format(formats[i], 8, types);
    printf("format %u: %zu", i, n);
    // long and size_t are not the same width here as on a 64-bit computer: the flags say the width in C's words.
    for (size_t j = 0; j < n && j < 8; j++) printf(" %d", types[j] & ~(PA_FLAG_LONG | PA_FLAG_LONG_LONG));
    puts("");
  }
  pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
  pthread_cond_t cond = PTHREAD_COND_INITIALIZER;
  struct timespec until, after;
  clock_gettime(CLOCK_MONOTONIC, &until);
  until.tv_nsec += 100000000;
  if (until.tv_nsec >= 1000000000) { until.tv_nsec -= 1000000000; until.tv_sec++; }
  pthread_mutex_lock(&mutex);
  int waited;
  while ((waited = pthread_cond_clockwait(&cond, &mutex, CLOCK_MONOTONIC, &until)) == 0) {}
  clock_gettime(CLOCK_MONOTONIC, &after);
  printf("clockwait timed out %d\n", waited != 0 && (after.tv_sec > until.tv_sec || (after.tv_sec == until.tv_sec && after.tv_nsec >= until.tv_nsec - 5000000)));
  pthread_mutex_unlock(&mutex);
  return 0;
}
