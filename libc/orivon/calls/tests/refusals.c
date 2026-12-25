// What Linux answers an ordinary user for an argument that is none, in the order it looks at them.
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <mqueue.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/syscall.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static const char *name(int e) {
  return e == EINVAL ? "EINVAL" : e == EPERM ? "EPERM" : e == ESPIPE ? "ESPIPE" : e == ESRCH ? "ESRCH" : e == EFAULT ? "EFAULT" : strerror(e);
}

#define SHOW(what, call) do { errno = 0; long r = (long)(call); printf("%s: %ld %s\n", what, r, r < 0 ? name(errno) : "-"); } while (0)

int main(void) {
  int ends[2], null = open("/dev/null", O_RDWR), zero = open("/dev/zero", O_RDONLY), folder = open(".", O_RDONLY);
  pipe(ends);
  write(ends[1], "bytes", 5);
  SHOW("sync_file_range of a device", sync_file_range(null, 0, 1, SYNC_FILE_RANGE_WRITE));
  SHOW("readahead of a device", readahead(zero, 0, 4096));
  SHOW("tee of a pipe to itself", tee(ends[0], ends[1], 5, 0));
  SHOW("splice of a folder", splice(folder, 0, ends[1], 0, 1, 0));
  SHOW("wait4 of the lowest number", wait4(INT_MIN, 0, 0, 0));
  struct timeval none = {0, -1}, fine = {100, 100};
  SHOW("settimeofday of no time", settimeofday(&none, 0));
  SHOW("settimeofday", settimeofday(&fine, 0));
  struct sigevent event = {.sigev_notify = -1};
  SHOW("mq_notify of no kind", mq_notify(0, &event));
  struct sched_param p = {0};
  SHOW("no such policy", syscall(SYS_sched_setscheduler, 1, 99, &p));
  timer_t timer;
  SHOW("timer_create", timer_create(CLOCK_MONOTONIC, 0, &timer));
  SHOW("timer_gettime with nowhere to write", timer_gettime(timer, 0));
  SHOW("securebits", prctl(27));
  SHOW("set securebits", prctl(28, 0));
  return 0;
}
