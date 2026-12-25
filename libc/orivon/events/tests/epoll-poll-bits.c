// build: fork
// Linux's poll and epoll bits are one set of numbers: a program registers with POLLIN and POLLOUT and reads the answer
// back with them, as libuv does.
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <unistd.h>

static void show(const char *what, int set, int how) {
  struct epoll_event out = { 0 };
  int n;
  sigset_t none;
  sigemptyset(&none);
  n = how == 0 ? epoll_wait(set, &out, 1, 100) : how == 1 ? epoll_pwait(set, &out, 1, 100, 0) : epoll_pwait(set, &out, 1, 100, &none);
  printf("%s: %d in %d out %d pri %d err %d hup %d rdhup %d\n", what, n, !!(out.events & POLLIN), !!(out.events & POLLOUT),
    !!(out.events & POLLPRI), !!(out.events & POLLERR), !!(out.events & POLLHUP), !!(out.events & POLLRDHUP));
}

int main(void) {
  int pair[2], pipes[2], set = epoll_create1(0);
  printf("same %d %d %d %d %d %d\n", EPOLLIN == POLLIN, EPOLLOUT == POLLOUT, EPOLLPRI == POLLPRI, EPOLLERR == POLLERR,
    EPOLLHUP == POLLHUP, EPOLLRDHUP == POLLRDHUP);
  socketpair(AF_UNIX, SOCK_STREAM, 0, pair);
  struct epoll_event event = { .events = POLLOUT, .data.fd = pair[0] };
  epoll_ctl(set, EPOLL_CTL_ADD, pair[0], &event);
  show("room", set, 0);
  event.events = POLLIN | POLLRDHUP;
  epoll_ctl(set, EPOLL_CTL_MOD, pair[0], &event);
  show("quiet", set, 1);
  write(pair[1], "x", 1);
  show("input", set, 2);
  shutdown(pair[1], SHUT_WR);
  show("peer done writing", set, 0);
  epoll_ctl(set, EPOLL_CTL_DEL, pair[0], 0);
  signal(SIGPIPE, SIG_IGN);
  pipe(pipes);
  event.events = POLLOUT;
  epoll_ctl(set, EPOLL_CTL_ADD, pipes[1], &event);
  close(pipes[0]);
  show("broken pipe", set, 0);
  return 0;
}
