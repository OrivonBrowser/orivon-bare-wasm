// covers: f:pipe f:ioctl f:epoll_wait f:open
// What random calls found: what each end of a pipe answers, and a path that asks for a folder where a file is.
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>

static void say(const char *what, long r) {
  if (r == -1) printf("%s: -1 %s\n", what, strerror(errno));
  else printf("%s: %ld\n", what, r);
}

int main(void) {
  int p[2], n = -1;
  pipe(p);
  write(p[1], "hello", 5);
  say("FIONREAD on the reading end", ioctl(p[0], FIONREAD, &n));
  printf("  %d\n", n);
  n = -1;
  say("FIONREAD on the writing end", ioctl(p[1], FIONREAD, &n));
  printf("  %d\n", n);
  int ep = epoll_create1(0);
  struct epoll_event e = { .events = EPOLLIN | EPOLLRDHUP }, got;
  epoll_ctl(ep, EPOLL_CTL_ADD, p[0], &e);
  close(p[1]);
  say("epoll_wait after the writer closed", epoll_wait(ep, &got, 1, 1000));
  printf("  in %d hup %d rdhup %d\n", !!(got.events & EPOLLIN), !!(got.events & EPOLLHUP), !!(got.events & EPOLLRDHUP));
  struct pollfd q = { p[0], POLLIN | POLLRDHUP, 0 };
  poll(&q, 1, 1000);
  printf("poll: in %d hup %d rdhup %d\n", !!(q.revents & POLLIN), !!(q.revents & POLLHUP), !!(q.revents & POLLRDHUP));
  close(open("file", O_CREAT | O_WRONLY, 0644));
  say("open file/. O_CREAT", open("file/.", O_CREAT | O_RDONLY, 0644) < 0 ? -1 : 0);
  say("open file/ O_CREAT", open("file/", O_CREAT | O_RDONLY, 0644) < 0 ? -1 : 0);
  say("open file/. to read", open("file/.", O_RDONLY) < 0 ? -1 : 0);
  unlink("file");
  return 0;
}
