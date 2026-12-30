// The CPU time clocks, clock(3) and times(2) while the program computes.
// covers: f:clock f:times f:clock_getcpuclockid f:clock_gettime f:clock_getres o:CLOCK_PROCESS_CPUTIME_ID o:CLOCK_THREAD_CPUTIME_ID
#include <pthread.h>
#include <time.h>
#include <sys/times.h>
#include "t.h"

static long long ns(clockid_t c) { struct timespec t; if (clock_gettime(c, &t)) return -1; return t.tv_sec * 1000000000LL + t.tv_nsec; }
static volatile double sink;
static void compute(int m) { long long end = ns(CLOCK_MONOTONIC) + m * 1000000LL; while (ns(CLOCK_MONOTONIC) < end) for (int i = 0; i < 10000; i++) sink += i; }
static void *worker(void *a) { compute(200); clockid_t c; pthread_getcpuclockid(pthread_self(), &c); *(long long *)a = ns(c); return NULL; }

int main(void) {
  struct tms tm0, tm1; clock_t c0 = clock(), w0 = times(&tm0); long long p0 = ns(CLOCK_PROCESS_CPUTIME_ID), t0 = ns(CLOCK_THREAD_CPUTIME_ID);
  compute(300);
  clock_t c1 = clock(), w1 = times(&tm1); long long p1 = ns(CLOCK_PROCESS_CPUTIME_ID), t1 = ns(CLOCK_THREAD_CPUTIME_ID);
  long hz = sysconf(_SC_CLK_TCK);
  SAY("clock advances %d, per second %ld", c1 - c0 >= CLOCKS_PER_SEC / 20, (long)CLOCKS_PER_SEC);
  SAY("process cpu advances %d thread cpu %d", p1 - p0 >= 50000000, t1 - t0 >= 50000000);
  SAY("clock agrees with the process clock %d", llabs((long long)c1 * (1000000000LL / CLOCKS_PER_SEC) - p1) < 100000000);
  SAY("tick %ld, times wall advances %d user+sys %d", hz, w1 - w0 >= hz / 5, (tm1.tms_utime + tm1.tms_stime) - (tm0.tms_utime + tm0.tms_stime) >= hz / 20);
  SAY("children none %d", tm1.tms_cutime == 0 && tm1.tms_cstime == 0);
  struct timespec r; R("getres process", clock_getres(CLOCK_PROCESS_CPUTIME_ID, &r)); SAY("fine %d", r.tv_nsec == 1); R("getres thread", clock_getres(CLOCK_THREAD_CPUTIME_ID, &r));
  clockid_t id; R("getcpuclockid self", clock_getcpuclockid(0, &id)); SAY("reads %d", ns(id) >= p1 - 100000000);
  R("by pid", clock_getcpuclockid(getpid(), &id)); SAY("reads %d", ns(id) >= p1 - 100000000);
  SAY("no such process: %s", en(clock_getcpuclockid(999999, &id)));
  long long w = 0; pthread_t th; pthread_create(&th, NULL, worker, &w); long long before = ns(CLOCK_THREAD_CPUTIME_ID); pthread_join(th, NULL);
  SAY("worker's own clock counts its work %d", w >= 50000000);
  SAY("waiting for it costs this thread little %d", ns(CLOCK_THREAD_CPUTIME_ID) - before < 100000000);
  return 0;
}
