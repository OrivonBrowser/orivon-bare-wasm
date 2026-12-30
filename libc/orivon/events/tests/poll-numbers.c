// <poll.h> has Linux's numbers: programs assert them at build time (lighttpd), hand them to epoll, store them in their
// own tables and pass them to syscall(). Each is asked and answered as a number here.
// covers: f:pipe f:poll f:socketpair
#define _GNU_SOURCE
#include <assert.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <sys/syscall.h>
#include <unistd.h>

static_assert(POLLIN == 1 && POLLPRI == 2 && POLLOUT == 4 && POLLERR == 8 && POLLHUP == 16 && POLLNVAL == 32, "poll");
static_assert(EPOLLIN == POLLIN && EPOLLOUT == POLLOUT && EPOLLHUP == POLLHUP && EPOLLERR == POLLERR, "epoll");

static void show(const char *what, int fd, int events) {
  struct pollfd p = { fd, events, -1 };
  int n = poll(&p, 1, 0);
  printf("%s: %d revents 0x%x events 0x%x\n", what, n, p.revents, p.events);
}

int main(void) {
  printf("%d %d %d %d %d %d %d %d %d %d %d\n", POLLIN, POLLPRI, POLLOUT, POLLERR, POLLHUP, POLLNVAL, POLLRDNORM, POLLRDBAND,
    POLLWRNORM, POLLWRBAND, POLLRDHUP);
  int pipes[2], pair[2];
  if (pipe(pipes) || socketpair(AF_UNIX, SOCK_STREAM, 0, pair)) return 1;
  show("empty", pipes[0], POLLIN);
  show("room", pipes[1], POLLOUT);
  show("room, asked as normal data", pipes[1], POLLWRNORM);
  write(pipes[1], "x", 1);
  show("input", pipes[0], POLLIN);
  show("input, both names", pipes[0], POLLIN | POLLRDNORM);
  show("input, as normal data", pipes[0], POLLRDNORM);
  show("nothing asked", pipes[0], 0);
  show("bare numbers", pipes[0], 5);
  close(pipes[1]);
  show("writer gone", pipes[0], POLLIN);
  shutdown(pair[1], SHUT_WR);
  show("peer done", pair[0], POLLIN | POLLRDHUP);
  close(pair[1]);
  show("peer gone", pair[0], POLLIN | POLLOUT | POLLRDHUP);
  show("no such descriptor", 99, POLLIN);
  show("negative", -1, POLLIN);
  signal(SIGPIPE, SIG_IGN);
  int broken[2];
  if (pipe(broken)) return 1;
  close(broken[0]);
  show("reader gone", broken[1], POLLOUT);

  // More than fit a copy on the stack.
  struct pollfd many[100];
  for (int i = 0; i < 100; i++) many[i] = (struct pollfd){ i % 2 ? pipes[0] : -1, POLLIN, -1 };
  int ready = poll(many, 100, 0);
  printf("many: %d first 0x%x last 0x%x\n", ready, many[0].revents, many[99].revents);

  struct timespec now = { 0, 0 };
  struct pollfd p = { pipes[0], POLLIN, 0 };
  int waited = ppoll(&p, 1, &now, 0);
  printf("ppoll: %d 0x%x\n", waited, p.revents);
  p.revents = 0;
  long called = syscall(SYS_ppoll, &p, (nfds_t)1, &now, 0, 8);
  printf("syscall: %ld 0x%x\n", called, p.revents);
  printf("nothing to watch: %d\n", poll(0, 0, 1));

  int set = epoll_create1(0);
  struct epoll_event event = { .events = POLLIN, .data.fd = pipes[0] }, out = { 0 };
  epoll_ctl(set, EPOLL_CTL_ADD, pipes[0], &event);
  int n = epoll_wait(set, &out, 1, 0);
  printf("epoll: %d 0x%x\n", n, (unsigned)out.events);
  return 0;
}
