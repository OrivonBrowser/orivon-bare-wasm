// The plain symbols answer objects built elsewhere, as Rust's libc crate from crates.io calls them: a clock is named by the
// address of _CLOCK_MONOTONIC or _CLOCK_REALTIME, and struct rusage holds the two times and nothing more.
// linux: no, the plain symbols' own types, which objects built elsewhere pass, are not Linux's
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>

extern const struct __clockid _CLOCK_MONOTONIC, _CLOCK_REALTIME;
int plain_getrusage(int, void *) __asm__("getrusage");

int main(void) {
  clockid_t monotonic = (clockid_t)&_CLOCK_MONOTONIC, realtime = (clockid_t)&_CLOCK_REALTIME;
  struct timespec t = {0, 0}, pause = {0, 1000000};
  printf("monotonic %d %d\n", clock_gettime(monotonic, &t), t.tv_sec > 0 || t.tv_nsec > 0);
  printf("realtime %d %d\n", clock_gettime(realtime, &t), t.tv_sec > 1000000000);
  printf("resolution %d %d\n", clock_getres(monotonic, &t), clock_getres(realtime, &t));
  printf("sleep %d\n", clock_nanosleep(monotonic, 0, &pause, 0));
  pthread_condattr_t attr;
  pthread_cond_t cond;
  pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
  pthread_condattr_init(&attr);
  int set = pthread_condattr_setclock(&attr, monotonic);
  pthread_cond_init(&cond, &attr);
  clock_gettime(monotonic, &t);
  pthread_mutex_lock(&lock);
  t.tv_nsec += 20000000;
  if (t.tv_nsec >= 1000000000) { t.tv_sec++; t.tv_nsec -= 1000000000; }
  int waited = pthread_cond_timedwait(&cond, &lock, &t);
  struct timespec now;
  clock_gettime(CLOCK_MONOTONIC, &now);
  printf("condition %d times out %d after its time %d\n", set, waited != 0, now.tv_sec > t.tv_sec || (now.tv_sec == t.tv_sec && now.tv_nsec >= t.tv_nsec));
  unsigned char room[512];
  memset(room, 0xAA, sizeof room);
  int got = plain_getrusage(0, room);
  size_t past = 0;
  for (size_t i = 2 * sizeof(struct timeval); i < sizeof room; i++) past += room[i] != 0xAA;
  printf("rusage %d written past the two times %zu\n", got, past);
  struct rusage whole;
  printf("the headers' own %d\n", getrusage(RUSAGE_SELF, &whole));
  return 0;
}
