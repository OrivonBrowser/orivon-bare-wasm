// The table says of clock, times and the CPU clocks of another thread or process: CPU time is the time the program has existed, waiting included.
// linux: no, Linux does not count a sleep as CPU time
// covers: f:clock f:times f:clock_getcpuclockid
#include <time.h>
#include <sys/times.h>
#include <sys/wait.h>
#include "t.h"

int main(void) {
  struct tms a, b; clock_t c0 = clock(), w0 = times(&a); clockid_t id; clock_getcpuclockid(0, &id); struct timespec p0, p1; clock_gettime(id, &p0);
  usleep(400000);
  clock_t c1 = clock(), w1 = times(&b); clock_gettime(id, &p1);
  SAY("clock counts the sleep %d", c1 - c0 >= CLOCKS_PER_SEC * 3 / 10);
  SAY("times counts the sleep %d", b.tms_utime + b.tms_stime - a.tms_utime - a.tms_stime >= sysconf(_SC_CLK_TCK) * 3 / 10);
  SAY("process clock counts the sleep %d", (p1.tv_sec - p0.tv_sec) * 1000000000LL + p1.tv_nsec - p0.tv_nsec >= 300000000);
  SAY("times returns the wall %d", w1 - w0 >= sysconf(_SC_CLK_TCK) * 3 / 10);
  return 0;
}
