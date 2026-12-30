// What F_SETPIPE_SZ answers sizes past what a pipe may have, and a full pipe in an epoll set.
// covers: f:fcntl
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <sys/epoll.h>
#include <unistd.h>

static const char *err(long result) {
  return result >= 0 ? "ok" : errno == EINVAL ? "EINVAL" : errno == EPERM ? "EPERM" : errno == EBUSY ? "EBUSY" : "other";
}

int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  int ends[2];
  pipe(ends);
  printf("past 2^31: %s\n", err(fcntl(ends[1], F_SETPIPE_SZ, (unsigned long)INT_MAX + 2)));
  printf("2^31 - 1: %s\n", err(fcntl(ends[1], F_SETPIPE_SZ, INT_MAX)));
  printf("past the limit: %s\n", err(fcntl(ends[1], F_SETPIPE_SZ, 1 << 30)));
  printf("still: %d\n", fcntl(ends[1], F_GETPIPE_SZ));
  printf("zero: %d\n", fcntl(ends[1], F_SETPIPE_SZ, 0));

  // LTP's epoll_wait06: a full pipe, then room made a little at a time.
  close(ends[0]);
  close(ends[1]);
  pipe(ends);
  int set = epoll_create1(0);
  struct epoll_event in = { EPOLLIN, { .fd = ends[0] } }, out = { EPOLLOUT, { .fd = ends[1] } }, got[4];
  epoll_ctl(set, EPOLL_CTL_ADD, ends[0], &in);
  epoll_ctl(set, EPOLL_CTL_ADD, ends[1], &out);
  fcntl(ends[1], F_SETFL, O_NONBLOCK);
  int size = fcntl(ends[1], F_GETPIPE_SZ), page = 4096, written = 0;  // the unit a Linux pipe frees room in
  static char buf[65536];
  while (write(ends[1], buf, 4096) > 0) written += 4096;
  printf("filled it: %d\n", written == size);
  int n = epoll_wait(set, got, 4, 0);
  printf("full: %d event, readable only %d\n", n, n == 1 && got[0].events == EPOLLIN);
  read(ends[0], buf, 1);
  n = epoll_wait(set, got, 4, 0);
  printf("one byte read: %d events\n", n);
  read(ends[0], buf, page - 1);
  n = epoll_wait(set, got, 4, 0);
  printf("one page read: %d events\n", n);
  read(ends[0], buf, 1);
  n = epoll_wait(set, got, 4, 0);
  printf("one byte more: %d events\n", n);
  return 0;
}
