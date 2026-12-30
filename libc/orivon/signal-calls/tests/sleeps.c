// sleep(3), usleep(3), nanosleep(2), clock_nanosleep(2): how long, and what they refuse.
// covers: f:sleep f:usleep f:nanosleep f:clock_nanosleep o:CLOCK_BOOTTIME_ALARM o:CLOCK_REALTIME_ALARM
#include <pthread.h>
#include <time.h>
#include "t.h"

static long long ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000 + t.tv_nsec / 1000000; }
#define T(what, call, atleast) do { long long t0 = ms(); errno = 0; long r = (call); int e = errno; long d = ms() - t0; SAY("%s: %ld %s long enough %d not far longer %d", what, r, r < 0 ? en(e) : "-", d >= (atleast) - 1, d < (atleast) + 1500); } while (0)
static void *thr(void *a) { struct timespec t = {0, (long)a * 1000000}; nanosleep(&t, NULL); return NULL; }

int main(void) {
  alarm(60);
  struct timespec q = {0, 200000000}, rem = {9, 9};
  T("sleep 1", sleep(1), 1000); T("sleep 0", sleep(0), 0);
  T("usleep", usleep(150000), 150); T("usleep 0", usleep(0), 0); T("usleep over a second", usleep(1200000), 1200);
  T("nanosleep", nanosleep(&q, &rem), 200); SAY("rem untouched %ld %ld", (long)rem.tv_sec, rem.tv_nsec);
  q.tv_nsec = 1; T("1 ns", nanosleep(&q, NULL), 0);
  q.tv_nsec = 1000000000; T("nsec too big", nanosleep(&q, NULL), 0);
  q.tv_nsec = -1; T("nsec negative", nanosleep(&q, NULL), 0);
  q = (struct timespec){-1, 0}; T("seconds negative", nanosleep(&q, NULL), 0);
  { long long t0 = ms(); for (int i = 0; i < 100; i++) { struct timespec s = {0, 1000000}; nanosleep(&s, NULL); } SAY("100 sleeps of 1 ms: at least 100 %d under 2 s %d", ms() - t0 >= 99, ms() - t0 < 2000); }
  static const int clocks[] = {CLOCK_REALTIME, CLOCK_MONOTONIC, CLOCK_BOOTTIME, CLOCK_TAI, CLOCK_THREAD_CPUTIME_ID, CLOCK_REALTIME_ALARM, CLOCK_BOOTTIME_ALARM, 1000};
  static const char *names[] = {"realtime", "monotonic", "boottime", "tai", "thread", "realalarm", "bootalarm", "bad"};
  for (int i = 0; i < 8; i++) {
    q = (struct timespec){0, 1000}; int r = clock_nanosleep(clocks[i], 0, &q, NULL); SAY("clock_nanosleep %s: %s", names[i], en(r));
  }
  for (int i = 0; i < 4; i++) {
    struct timespec at; clock_gettime(clocks[i], &at); at.tv_nsec += 200000000; if (at.tv_nsec >= 1000000000) { at.tv_nsec -= 1000000000; at.tv_sec++; }
    T(names[i], clock_nanosleep(clocks[i], TIMER_ABSTIME, &at, NULL), 200);
    T("again, now past", clock_nanosleep(clocks[i], TIMER_ABSTIME, &at, NULL), 0);
    at = (struct timespec){0, 0}; T("at zero", clock_nanosleep(clocks[i], TIMER_ABSTIME, &at, NULL), 0);
    at.tv_nsec = -1; SAY("absolute bad nsec: %s", en(clock_nanosleep(clocks[i], TIMER_ABSTIME, &at, NULL)));
  }
  q = (struct timespec){0, 300000000}; T("relative monotonic", clock_nanosleep(CLOCK_MONOTONIC, 0, &q, &rem), 300);
  { pthread_t t[50]; long long t0 = ms(); for (int i = 0; i < 50; i++) pthread_create(&t[i], NULL, thr, (void *)200L); for (int i = 0; i < 50; i++) pthread_join(t[i], NULL); SAY("50 threads sleep together: %d", ms() - t0 >= 199 && ms() - t0 < 3000); }
  return 0;
}
