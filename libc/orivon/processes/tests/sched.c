// The scheduling calls, for the ordinary policies and for those an ordinary user may not take.
// build: fork
// covers: f:sched_yield f:sched_get_priority_max f:sched_get_priority_min f:sched_setscheduler f:sched_getparam f:sched_getscheduler f:sched_rr_get_interval f:sched_setparam
#include "common.h"
#include <sched.h>

int main(void) {
  struct sched_param p = {0}, g;
  SAY("yield", sched_yield());
  int pols[] = {SCHED_OTHER, SCHED_FIFO, SCHED_RR, SCHED_BATCH, SCHED_IDLE, 4, 99, -1};
  for (unsigned i = 0; i < sizeof pols / sizeof *pols; i++) {
    errno = 0; int a = sched_get_priority_max(pols[i]); int ea = errno; int b = sched_get_priority_min(pols[i]);
    printf("policy %d: max %d %s min %d\n", pols[i], a, en(a < 0 ? ea : 0), b);
  }
  SAY("getscheduler 0", sched_getscheduler(0));
  SAY("getscheduler own", sched_getscheduler(getpid()));
  SAY("getscheduler -1", sched_getscheduler(-1));
  SAY("getscheduler nobody", sched_getscheduler(999999));
  memset(&g, 0x55, sizeof g);
  SAY("getparam", sched_getparam(0, &g)); printf("priority %d\n", g.sched_priority);
  SAY("getparam -1", sched_getparam(-1, &g));
  SAY("getparam NULL", sched_getparam(0, 0));
  SAY("getparam nobody", sched_getparam(999999, &g));
  SAY("setparam 0", sched_setparam(0, &p));
  p.sched_priority = 1; SAY("setparam 1 under OTHER", sched_setparam(0, &p));
  p.sched_priority = 0; SAY("setparam NULL", sched_setparam(0, 0));
  SAY("setparam -1", sched_setparam(-1, &p));
  SAY("setparam nobody", sched_setparam(999999, &p));
  SAY("set OTHER", sched_setscheduler(0, SCHED_OTHER, &p));
  SAY("set OTHER with priority", (p.sched_priority = 5, sched_setscheduler(0, SCHED_OTHER, &p)));
  p.sched_priority = 1; SAY("set FIFO", sched_setscheduler(0, SCHED_FIFO, &p));
  SAY("set RR", sched_setscheduler(0, SCHED_RR, &p));
  p.sched_priority = 0; SAY("set FIFO priority 0", sched_setscheduler(0, SCHED_FIFO, &p));
  p.sched_priority = 100; SAY("set FIFO priority 100", sched_setscheduler(0, SCHED_FIFO, &p));
  p.sched_priority = 0; SAY("set policy 99", sched_setscheduler(0, 99, &p));
  SAY("set nobody", sched_setscheduler(999999, SCHED_OTHER, &p));
  SAY("set NULL", sched_setscheduler(0, SCHED_OTHER, 0));
  SAY("set BATCH", sched_setscheduler(0, SCHED_BATCH, &p));
  SAY("now BATCH", sched_getscheduler(0));
  { pid_t c = fork(); if (c == 0) { printf("child has policy %d\n", sched_getscheduler(0)); fflush(stdout); _exit(0); } await("child", c); }
  SAY("back to OTHER", sched_setscheduler(0, SCHED_OTHER, &p));
  SAY("set IDLE", sched_setscheduler(0, SCHED_IDLE, &p));
  SAY("now IDLE", sched_getscheduler(0));
  struct timespec ts = {-1, -1};
  SAY("set back", sched_setscheduler(0, SCHED_OTHER, &p));
  SAY("rr interval", sched_rr_get_interval(0, &ts)); printf("interval sane %d\n", ts.tv_sec == 0 && ts.tv_nsec >= 0 && ts.tv_nsec < 1000000000);
  SAY("rr interval -1", sched_rr_get_interval(-1, &ts));
  SAY("rr interval nobody", sched_rr_get_interval(999999, &ts));
  SAY("rr interval NULL", sched_rr_get_interval(0, 0));
  { int pp[2]; if (pipe(pp)) return 1; fflush(stdout); pid_t c = fork(); if (c == 0) { close(pp[1]); char b; if (read(pp[0], &b, 1) < 0) {} _exit(0); }
    SAY("child's scheduler", sched_getscheduler(c)); SAY("set child BATCH", sched_setscheduler(c, SCHED_BATCH, &p)); SAY("child's now", sched_getscheduler(c)); SAY("mine stays", sched_getscheduler(0));
    close(pp[0]); close(pp[1]); await("child", c); }
  return 0;
}
