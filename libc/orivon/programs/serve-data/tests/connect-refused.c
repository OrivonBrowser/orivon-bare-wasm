// A connect that does not wait to a port nobody listens on: the program learns of the refusal from poll, epoll, SO_ERROR
// and the next send.
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <unistd.h>
static int start(void) {
  struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons(1)};
  a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  int fd = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
  int r = connect(fd, (struct sockaddr *)&a, sizeof a);
  int was = errno;
  printf("connect %d inprogress %d\n", r, was == EINPROGRESS);
  return fd;
}
static void report(int fd) {
  int err = -1; socklen_t n = sizeof err;
  getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &n);
  printf("so_error refused %d\n", err == ECONNREFUSED);
}
int main(void) {
  int fd = start();
  struct pollfd p = {fd, POLLOUT, 0};
  int ready = poll(&p, 1, 3000);
  printf("poll %d out %d err %d\n", ready, !!(p.revents & POLLOUT), !!(p.revents & POLLERR));
  report(fd);
  fd = start();
  int ep = epoll_create1(0);
  struct epoll_event e = {.events = EPOLLOUT | EPOLLET, .data.fd = fd}, got;
  epoll_ctl(ep, EPOLL_CTL_ADD, fd, &e);
  int n = epoll_wait(ep, &got, 1, 3000);
  printf("epoll %d out %d err %d\n", n, n > 0 && !!(got.events & EPOLLOUT), n > 0 && !!(got.events & EPOLLERR));
  report(fd);
  fd = start();
  usleep(200000);
  int sent = send(fd, "x", 1, MSG_NOSIGNAL), why = errno;
  printf("send %d refused %d\n", sent, why == ECONNREFUSED);
  return 0;
}
