// What a timer descriptor answers to the other calls, and the alarm clock to an ordinary user.
// covers: f:timerfd_create
#include <sys/timerfd.h>
#include "t.h"

int main(void) {
  char b[8] = {0}; int fd = timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK);
  R("write", write(fd, b, 8)); R("lseek", lseek(fd, 0, SEEK_CUR));
  R("alarm clock as a user", timerfd_create(CLOCK_REALTIME_ALARM, 0));
  return 0;
}
