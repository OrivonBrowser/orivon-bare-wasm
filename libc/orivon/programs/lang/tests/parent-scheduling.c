// A program may read how the process that started it is scheduled, as a runtime's own tests do.
// covers: f:getppid f:sched_getscheduler
#include <sched.h>
#include <stdio.h>
#include <unistd.h>

int main (void) {
  struct sched_param param = { .sched_priority = 7 };
  printf("policy of the parent: %d\n", sched_getscheduler(getppid()));
  int result = sched_getparam(getppid(), &param);
  printf("its priority: %d %d\n", result, param.sched_priority);
  printf("a process that is not there: %d\n", sched_getscheduler(99999999) < 0);
  return 0;
}
