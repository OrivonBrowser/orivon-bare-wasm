// What epoll_ctl answers without an event to read.
// covers: f:epoll_ctl
#define _GNU_SOURCE
#include <errno.h>
#include <stdio.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <unistd.h>

static void show(const char *label, int result) {
  printf("%s: %s\n", label, !result ? "ok" : errno == EFAULT ? "EFAULT" : errno == EBADF ? "EBADF" : errno == EINVAL ? "EINVAL"
    : errno == ENOENT ? "ENOENT" : errno == EPERM ? "EPERM" : "other");
}

int main(void) {
  int set = epoll_create1(0), fd = eventfd(0, 0);
  show("add", epoll_ctl(set, EPOLL_CTL_ADD, fd, 0));
  show("mod", epoll_ctl(set, EPOLL_CTL_MOD, fd, 0));
  show("del of what is not there", epoll_ctl(set, EPOLL_CTL_DEL, fd, 0));
  show("add, closed", epoll_ctl(set, EPOLL_CTL_ADD, 77, 0));
  show("add, not a set", epoll_ctl(fd, EPOLL_CTL_ADD, fd, 0));
  struct epoll_event event = { EPOLLIN, { 0 } };
  show("add", epoll_ctl(set, EPOLL_CTL_ADD, fd, &event));
  show("del", epoll_ctl(set, EPOLL_CTL_DEL, fd, 0));
  return 0;
}
