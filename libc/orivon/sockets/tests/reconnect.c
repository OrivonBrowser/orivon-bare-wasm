// What a socket answers to connect after a connection was refused: the first one that waited reports it, then a new attempt.
// build: eh
// covers: f:connect
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static const char *err(long result) {
  if (result >= 0) return "ok";
  return errno == ECONNREFUSED ? "ECONNREFUSED" : errno == EINPROGRESS ? "EINPROGRESS" : errno == ECONNABORTED ? "ECONNABORTED"
    : errno == EISCONN ? "EISCONN" : errno == EALREADY ? "EALREADY" : errno == EAGAIN ? "EAGAIN" : "other";
}

static int so_error(int fd) {
  int error = -1;
  socklen_t length = sizeof error;
  getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &length);
  return error == ECONNREFUSED ? 1 : error;
}

static int revents(int fd) {
  struct pollfd p = { fd, POLLIN | POLLOUT, 0 };
  poll(&p, 1, 2000);
  // By name: the numbers differ.
  return !!(p.revents & POLLIN) | !!(p.revents & POLLOUT) << 1 | !!(p.revents & POLLERR) << 2 | !!(p.revents & POLLHUP) << 3;
}

int main(void) {
  // A port nobody listens on: one that was bound and given back.
  struct sockaddr_in closed = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
  socklen_t length = sizeof closed;
  int spare = socket(AF_INET, SOCK_STREAM, 0);
  bind(spare, (struct sockaddr *)&closed, sizeof closed);
  getsockname(spare, (struct sockaddr *)&closed, &length);
  close(spare);
  struct sockaddr *to = (struct sockaddr *)&closed;

  int fd = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
  printf("connect %s\n", err(connect(fd, to, sizeof closed)));
  printf("events %d\n", revents(fd));
  printf("again %s\n", err(connect(fd, to, sizeof closed)));
  printf("so_error after %d\n", so_error(fd));
  printf("third %s\n", err(connect(fd, to, sizeof closed)));
  printf("events %d\n", revents(fd));
  printf("so_error %d\n", so_error(fd));
  printf("after it was read %s\n", err(connect(fd, to, sizeof closed)));
  printf("events %d\n", revents(fd));
  printf("so_error %d\n", so_error(fd));
  close(fd);

  fd = socket(AF_INET, SOCK_STREAM, 0);
  printf("blocking %s\n", err(connect(fd, to, sizeof closed)));
  printf("so_error %d\n", so_error(fd));
  printf("blocking again %s\n", err(connect(fd, to, sizeof closed)));
  printf("blocking third %s\n", err(connect(fd, to, sizeof closed)));
  close(fd);
  return 0;
}
