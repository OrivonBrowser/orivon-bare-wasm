// A sleep a signal's handler cuts short: what it returns and what is left, with and without SA_RESTART.
// covers: f:sleep f:usleep f:nanosleep f:clock_nanosleep b:53
#include <pthread.h>
#include <time.h>
#include <sys/time.h>
#include "t.h"

static volatile int runs; static void h(int s) { runs++; }
static long long ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000 + t.tv_nsec / 1000000; }
static void arm(void) { runs = 0; struct itimerval it = {{0, 0}, {0, 100000}}; setitimer(ITIMER_REAL, &it, NULL); }
#define T(what, call) do { arm(); long long t0 = ms(); errno = 0; long r = (call); int e = errno; SAY("%s: %d %s handler %d whole time %d", what, r < 0 ? -1 : (int)r, r < 0 ? en(what[0] == 'c' ? (int)-r : e) : "-", runs, ms() - t0 >= 999); } while (0)

int main(void) {
  alarm(0);
  for (int flags = 0; flags < 2; flags++) {
    struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_handler = h; sa.sa_flags = flags ? SA_RESTART : 0; sigaction(SIGALRM, &sa, NULL);
    struct timespec q = {1, 0}, rem = {9, 9};
    arm(); { unsigned r = sleep(1); SAY("sleep: left a second or none %d handler %d", r <= 1, runs); }
    T("usleep", usleep(1000000));
    T("nanosleep", nanosleep(&q, &rem)); SAY("about 0.9 s left %d", rem.tv_sec == 0 && rem.tv_nsec > 500000000 && rem.tv_nsec < 950000000);
    T("clock_nanosleep", -clock_nanosleep(CLOCK_MONOTONIC, 0, &q, &rem));
    struct timespec at; clock_gettime(CLOCK_MONOTONIC, &at); at.tv_sec++;
    T("clock_nanosleep absolute", -clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &at, NULL));
  }
  return 0;
}
