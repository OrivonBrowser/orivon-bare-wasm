// A port that is bound and not listening refuses a connection, blocking or not, and takes one once it listens.
// covers: f:accept
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>

int main(void) {
  struct sockaddr_in at = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
  socklen_t length = sizeof at;
  int held = socket(AF_INET, SOCK_STREAM, 0), one = socket(AF_INET, SOCK_STREAM, 0);
  bind(held, (struct sockaddr *)&at, sizeof at);
  getsockname(held, (struct sockaddr *)&at, &length);

  int r = connect(one, (struct sockaddr *)&at, sizeof at);
  printf("blocking %d refused %d\n", r, errno == ECONNREFUSED);
  close(one);

  one = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
  r = connect(one, (struct sockaddr *)&at, sizeof at);
  printf("nonblocking %d in progress %d\n", r, errno == EINPROGRESS);
  struct pollfd waited = { one, POLLOUT, 0 };
  int error = 0;
  socklen_t size = sizeof error;
  poll(&waited, 1, 2000);
  getsockopt(one, SOL_SOCKET, SO_ERROR, &error, &size);
  printf("error %d hangup %d refused %d\n", !!(waited.revents & POLLERR), !!(waited.revents & POLLHUP), error == ECONNREFUSED);
  close(one);

  listen(held, 4);
  one = socket(AF_INET, SOCK_STREAM, 0);
  r = connect(one, (struct sockaddr *)&at, sizeof at);
  printf("listening %d accepted %d\n", r, accept(held, 0, 0) >= 0);
  return 0;
}
