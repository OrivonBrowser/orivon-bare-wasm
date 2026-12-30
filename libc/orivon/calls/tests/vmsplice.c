// vmsplice puts into a pipe what it has room for and says how much, so one thread can fill it and drain it.
// covers: f:read
#include <errno.h>
#include <fcntl.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/eventfd.h>
#include <sys/uio.h>
#include <unistd.h>

int main(void) {
  static char out[1 << 17], in[1 << 16];
  int ends[2];
  pipe(ends);
  struct iovec all = {out, sizeof out};
  long put = vmsplice(ends[1], &all, 1, 0);
  printf("some of it %d\n", put > 0 && put <= 1 << 16);
  errno = 0;
  long more = vmsplice(ends[1], &all, 1, SPLICE_F_NONBLOCK);
  printf("full: %ld, would wait %d\n", more, errno == EAGAIN);
  printf("drained %d\n", read(ends[0], in, sizeof in) == put);
  size_t left = sizeof out;
  char *at = out;
  while (left) {
    struct iovec rest = {at, left};
    long n = vmsplice(ends[1], &rest, 1, 0);
    if (n <= 0 || read(ends[0], in, sizeof in) != n) break;
    at += n, left -= n;
  }
  printf("left %zu\n", left);
  errno = 0;
  long into = splice(ends[0], 0, eventfd(0, 0), 0, 1, 0);
  printf("an empty pipe into a counter: %ld, EINVAL %d\n", into, errno == EINVAL);
  return 0;
}
