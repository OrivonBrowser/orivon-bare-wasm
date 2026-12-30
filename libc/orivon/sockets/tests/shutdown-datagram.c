// A datagram socket shut for writing sends no more, and its peer hears nothing of it: a read there still waits.
// covers: f:poll f:read f:shutdown
#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>

int main(void) {
  int s[2];
  char c;
  socketpair(AF_UNIX, SOCK_DGRAM, 0, s);
  printf("shutdown: %d\n", shutdown(s[0], SHUT_WR));
  struct pollfd p = { .fd = s[1], .events = POLLIN };
  printf("the peer has something to read: %d\n", poll(&p, 1, 100));
  errno = 0;
  ssize_t n = send(s[0], "x", 1, MSG_NOSIGNAL);
  printf("send: %zd %s\n", n, errno == EPIPE ? "EPIPE" : "other");
  send(s[1], "y", 1, 0);
  printf("it still receives: %zd\n", read(s[0], &c, 1));
  return 0;
}
