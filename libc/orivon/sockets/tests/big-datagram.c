// A datagram of a socket pair holds half of what SO_SNDBUF says, as programs that size their messages by it expect.
// covers: f:send
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  int fds[2], size = 0;
  socklen_t length = sizeof size;
  socketpair(AF_UNIX, SOCK_DGRAM, 0, fds);
  getsockopt(fds[0], SOL_SOCKET, SO_SNDBUF, &size, &length);
  size /= 2;
  char *data = malloc(size);
  memset(data, 5, size);
  printf("sent whole: %d\n", send(fds[0], data, size, 0) == size);
  memset(data, 0, size);
  int whole = recv(fds[1], data, size, 0) == size;
  printf("received whole: %d %d\n", whole, data[size - 1]);
  return 0;
}
