// clock_gettime(2), clock_getres(2), time(2), gettimeofday(2), ftime(3), timespec_get(3) for every clock.
// covers: f:clock_gettime f:clock_getres f:time f:gettimeofday f:ftime f:timespec_get o:CLOCK_MONOTONIC o:CLOCK_REALTIME o:CLOCK_BOOTTIME o:CLOCK_MONOTONIC_COARSE o:CLOCK_MONOTONIC_RAW o:CLOCK_REALTIME_COARSE o:CLOCK_TAI o:CLOCK_BOOTTIME_ALARM o:CLOCK_REALTIME_ALARM
#include <pthread.h>
#include <time.h>
#include <sys/time.h>
#include <sys/timeb.h>
#include "t.h"

static long long ns(clockid_t c) { struct timespec t; if (clock_gettime(c, &t)) return -1; return t.tv_sec * 1000000000LL + t.tv_nsec; }
static void msleep(int m) { struct timespec t = {m / 1000, (m % 1000) * 1000000L}; while (nanosleep(&t, &t) && errno == EINTR) ; }
static volatile int backwards;
static void *hammer(void *a) { long long last = 0; for (int i = 0; i < 20000; i++) { long long n = ns(CLOCK_MONOTONIC); if (n < last) backwards++; last = n; } return a; }

int main(void) {
  static const struct { const char *n; clockid_t id; int real, coarse, alarm; } all[] = {
    {"REALTIME", CLOCK_REALTIME, 1, 0, 0}, {"MONOTONIC", CLOCK_MONOTONIC, 0, 0, 0}, {"BOOTTIME", CLOCK_BOOTTIME, 0, 0, 0}, {"MONOTONIC_COARSE", CLOCK_MONOTONIC_COARSE, 0, 1, 0},
    {"MONOTONIC_RAW", CLOCK_MONOTONIC_RAW, 0, 0, 0}, {"REALTIME_COARSE", CLOCK_REALTIME_COARSE, 1, 1, 0}, {"TAI", CLOCK_TAI, 1, 0, 0}, {"BOOTTIME_ALARM", CLOCK_BOOTTIME_ALARM, 0, 0, 1}, {"REALTIME_ALARM", CLOCK_REALTIME_ALARM, 1, 0, 1}};
  for (int i = 0; i < 9; i++) {
    struct timespec a, b, res = {-1, -1};
    errno = 0; int r = clock_gettime(all[i].id, &a); msleep(120); clock_gettime(all[i].id, &b);
    long long d = (b.tv_sec - a.tv_sec) * 1000000000LL + (b.tv_nsec - a.tv_nsec);
    SAY("%s: read %d nsec in range %d advances with a sleep %d", all[i].n, r, a.tv_nsec >= 0 && a.tv_nsec < 1000000000, d >= 100000000 && d < 2000000000);
    if (all[i].real) SAY("%s: after 2020 %d", all[i].n, a.tv_sec > 1577836800);
    r = clock_getres(all[i].id, &res); SAY("%s: getres %d seconds %ld fine %d coarse %d", all[i].n, r, (long)res.tv_sec, res.tv_nsec == 1, res.tv_nsec > 1000 && res.tv_nsec <= 20000000);
    R("getres null", clock_getres(all[i].id, NULL));
  }
  long long d = ns(CLOCK_TAI) - ns(CLOCK_REALTIME); SAY("TAI minus realtime is whole or nothing: under 40 s %d", d >= -1000000 && d < 40000000000LL);
  SAY("BOOTTIME not behind MONOTONIC %d", ns(CLOCK_BOOTTIME) + 1000000 >= ns(CLOCK_MONOTONIC));
  long long m = ns(CLOCK_MONOTONIC), c = ns(CLOCK_MONOTONIC_COARSE); SAY("coarse near fine %d", llabs(m - c) < 100000000);
  pthread_t t[4]; for (int i = 0; i < 4; i++) pthread_create(&t[i], NULL, hammer, NULL); for (int i = 0; i < 4; i++) pthread_join(t[i], NULL); SAY("monotonic never goes back in a thread %d", !backwards);
  struct timespec x = {0, 0};
  R("gettime bad clock", clock_gettime(1000, &x)); R("gettime clock 10", clock_gettime(10, &x)); R("getres bad clock", clock_getres(1000, &x));

  time_t s, s2; s = time(&s2); SAY("time: both %d near realtime %d", s == s2, llabs(s - ns(CLOCK_REALTIME) / 1000000000) <= 1); SAY("time null %d", time(NULL) >= s);
  struct timeval tv; struct timezone tz = {99, 99}; R("gettimeofday", gettimeofday(&tv, NULL)); SAY("usec in range %d near %d", tv.tv_usec >= 0 && tv.tv_usec < 1000000, llabs(tv.tv_sec - s) <= 1);
  R("gettimeofday tz", gettimeofday(&tv, &tz)); SAY("tz zeroed %d %d", tz.tz_minuteswest, tz.tz_dsttime);
  struct timeb tb; R("ftime", ftime(&tb)); SAY("ftime near %d millis %d", llabs(tb.time - s) <= 1, tb.millitm < 1000);
  struct timespec ts = {0, 0}; R("timespec_get", timespec_get(&ts, TIME_UTC)); SAY("near %d nsec %d", llabs(ts.tv_sec - s) <= 1, ts.tv_nsec >= 0 && ts.tv_nsec < 1000000000); R("timespec_get bad base", timespec_get(&ts, 99));
  return 0;
}
