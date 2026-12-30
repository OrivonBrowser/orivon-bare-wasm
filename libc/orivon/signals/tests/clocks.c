// covers: f:clock_getcpuclockid f:clock_gettime f:clock_nanosleep f:pthread_condattr_getclock f:pthread_condattr_setclock f:pthread_getcpuclockid
// covers: f:pthread_self
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
int main(void) {
  clockid_t ids[] = { CLOCK_REALTIME, CLOCK_MONOTONIC, CLOCK_PROCESS_CPUTIME_ID, CLOCK_THREAD_CPUTIME_ID, CLOCK_MONOTONIC_RAW, CLOCK_REALTIME_COARSE, CLOCK_MONOTONIC_COARSE, CLOCK_BOOTTIME, CLOCK_TAI };
  for (int i = 0; i < 9; i++) {
    struct timespec a, b, res; int r = clock_gettime(ids[i], &a); int s = clock_getres(ids[i], &res);
    clock_gettime(ids[i], &b);
    printf("%d get %d res %d fine %d forward %d\n", (int)ids[i], r, s, res.tv_sec == 0 && res.tv_nsec < 20000000, b.tv_sec > a.tv_sec || (b.tv_sec == a.tv_sec && b.tv_nsec >= a.tv_nsec));
  }
  struct timespec r, t, m; clock_gettime(CLOCK_REALTIME, &r); clock_gettime(CLOCK_TAI, &t); clock_gettime(CLOCK_MONOTONIC, &m);
  printf("tai near %d monotonic small %d\n", t.tv_sec - r.tv_sec >= 0 && t.tv_sec - r.tv_sec <= 40, m.tv_sec >= 0);
  clockid_t c = -5; int g = clock_getcpuclockid(0, &c); printf("cpuclock %d %d\n", g, clock_gettime(c, &t));
  printf("own %d\n", clock_getcpuclockid(getpid(), &c));
  printf("nobody %d\n", clock_getcpuclockid(999999, &c) == ESRCH);
  g = pthread_getcpuclockid(pthread_self(), &c); printf("thread %d %d\n", g, clock_gettime(c, &t));
  int which[] = { CLOCK_REALTIME, CLOCK_MONOTONIC, CLOCK_BOOTTIME, CLOCK_TAI };
  for (int i = 0; i < 4; i++) {
    clock_gettime(which[i], &t); t.tv_nsec += 50000000; if (t.tv_nsec >= 1000000000) t.tv_sec++, t.tv_nsec -= 1000000000;
    int e = clock_nanosleep(which[i], TIMER_ABSTIME, &t, 0); clock_gettime(which[i], &m);
    printf("abs %d %d reached %d\n", which[i], e, m.tv_sec > t.tv_sec || (m.tv_sec == t.tv_sec && m.tv_nsec >= t.tv_nsec - 1000000));
  }
  printf("thread clock sleep %d\n", clock_nanosleep(CLOCK_THREAD_CPUTIME_ID, 0, &(struct timespec){0, 1}, 0) == EINVAL);
  printf("bad nsec %d\n", clock_nanosleep(CLOCK_MONOTONIC, 0, &(struct timespec){0, 2000000000}, 0) == EINVAL);
  pthread_condattr_t a; pthread_condattr_init(&a); clockid_t got = -1; pthread_condattr_setclock(&a, CLOCK_MONOTONIC); pthread_condattr_getclock(&a, &got); printf("condattr %d\n", got == CLOCK_MONOTONIC);
  return 0;
}
// (checked below main by a constructor, so that the lines above stay as they are)
#include <stdlib.h>
__attribute__((destructor)) static void clock_numbers(void) {
  struct timespec now = {0};
  clockid_t id;
  printf("clock per second: %ld\n", (long)CLOCKS_PER_SEC);
  int result = clock_settime(CLOCK_MONOTONIC, &now);
  printf("monotonic set: %d %d\n", result, errno == EINVAL);
  printf("negative pid: %d\n", clock_getcpuclockid(-2, &id) == ESRCH);
}
