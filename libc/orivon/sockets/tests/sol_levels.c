// The socket levels a program names when it asks for kernel TLS or a netlink option.
#include <errno.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <stdio.h>
#include <sys/socket.h>

int main(void) {
  printf("%d %d %d %d %d %d\n", SOL_RAW, SOL_PACKET, SOL_NETLINK, SOL_ALG, SOL_TLS, SOL_XDP);
  int fd = socket(AF_INET, SOCK_STREAM, 0), on = 1;
  int got = setsockopt(fd, SOL_TLS, 1, &on, sizeof on);
  printf("SOL_TLS without the ULP: %d %d\n", got, got < 0 && (errno == ENOPROTOOPT || errno == EOPNOTSUPP));
  return 0;
}
