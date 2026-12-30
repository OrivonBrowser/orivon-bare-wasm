// covers: f:mkfifo f:poll f:epoll_wait f:tee f:splice f:fcntl
// A FIFO's reader hears that the writers have left, whichever of the two was opened first; a size set on it lasts only as
// long as some end is open; and moving no bytes moves none, whatever it is asked of.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/epoll.h>
#include <sys/stat.h>

static void asked(const char *when, int fd) {
  struct pollfd p = { fd, POLLIN, 0 };
  int r = poll(&p, 1, 2000);
  printf("%s: poll %d, input %d, hang-up %d\n", when, r, !!(p.revents & POLLIN), !!(p.revents & POLLHUP));
}

int main(void) {
  unlink("f");
  mkfifo("f", 0600);
  /* The writer is there first. */
  int keep = open("f", O_RDWR | O_NONBLOCK), w = open("f", O_WRONLY | O_NONBLOCK), r = open("f", O_RDONLY | O_NONBLOCK);
  close(keep);
  int ep = epoll_create1(0);
  struct epoll_event e = { .events = EPOLLIN };
  epoll_ctl(ep, EPOLL_CTL_ADD, r, &e);
  close(w);
  asked("writer first, gone", r);
  int n = epoll_wait(ep, &e, 1, 2000);
  printf("epoll: %d, hang-up %d\n", n, n > 0 && !!(e.events & EPOLLHUP));
  close(r), close(ep);

  /* The reader is there first: nothing to tell until a writer has been. */
  r = open("f", O_RDONLY | O_NONBLOCK);
  struct pollfd p = { r, POLLIN, 0 };
  printf("before any writer: poll %d\n", poll(&p, 1, 0));
  w = open("f", O_WRONLY | O_NONBLOCK);
  close(w);
  asked("reader first, writer gone", r);
  close(r);

  r = open("f", O_RDWR | O_NONBLOCK);
  fcntl(r, F_SETPIPE_SZ, 4096);
  printf("size while open: %d\n", fcntl(r, F_GETPIPE_SZ));
  close(r);
  r = open("f", O_RDWR | O_NONBLOCK);
  printf("size once all had closed: %d\n", fcntl(r, F_GETPIPE_SZ));

  int a[2];
  pipe(a);
  long t = tee(a[1], a[1], 0, 0);
  printf("tee of nothing: %ld\n", t);
  t = splice(a[1], 0, r, 0, 0, 0);
  printf("splice of nothing: %ld\n", t);
  t = splice(-1, 0, -1, 0, 0, 0);
  printf("splice of nothing between nothing: %ld\n", t);
  unlink("f");
  return 0;
}
