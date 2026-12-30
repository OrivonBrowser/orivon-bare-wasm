// sendto with no address sends to the socket's own peer, whatever the length says; an unconnected socket has none.
// covers: f:recv
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static void sent(const char *what, ssize_t answer) {
  int error = answer < 0 ? errno : 0;
  printf("%s: %d %s\n", what, (int)answer, error == 0 ? "ok" : error == EDESTADDRREQ ? "EDESTADDRREQ" : error == EFAULT ? "EFAULT" : strerror(error));
}

int main(void) {
  char got[16] = {0};
  int pair[2];
  socketpair(AF_UNIX, SOCK_STREAM, 0, pair);
  sent("stream", sendto(pair[0], "abc", 3, 0, NULL, 0));
  sent("stream with a length", sendto(pair[0], "de", 2, 0, NULL, 16));
  ssize_t size = 0;
  while (size < 5) size += read(pair[1], got + size, 5 - size);
  printf("read %d %s\n", (int)size, got);
  sent("nothing at NULL of a length", sendto(pair[0], NULL, 3, 0, NULL, 0));

  struct sockaddr_in address = {.sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
  socklen_t length = sizeof address;
  int receiver = socket(AF_INET, SOCK_DGRAM, 0), sender = socket(AF_INET, SOCK_DGRAM, 0);
  bind(receiver, (struct sockaddr *)&address, sizeof address);
  getsockname(receiver, (struct sockaddr *)&address, &length);
  sent("datagram before connect", sendto(sender, "x", 1, 0, NULL, 0));
  connect(sender, (struct sockaddr *)&address, sizeof address);
  sent("datagram", sendto(sender, "wxyz", 4, 0, NULL, 0));
  sent("empty datagram", sendto(sender, NULL, 0, 0, NULL, 0));
  printf("received %d\n", (int)recv(receiver, got, sizeof got, 0));
  printf("received %d\n", (int)recv(receiver, got, sizeof got, 0));
  return 0;
}
