// linux: no, the computer it was written on has no IPv6; the expected lines follow ipv6(7)
// A server on every IPv4 address and one on every IPv6 address with IPV6_V6ONLY take the same port, as
// Socket.tcp_server_sockets does it: without V6ONLY the second bind is refused.
#include <errno.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
static void pair(int only) {
  int one = 1, four = socket(AF_INET, SOCK_STREAM, 0), six = socket(AF_INET6, SOCK_STREAM, 0);
  struct sockaddr_in a = { .sin_family = AF_INET };
  socklen_t length = sizeof a;
  int bound4 = bind(four, (struct sockaddr *)&a, sizeof a);
  listen(four, 1);
  getsockname(four, (struct sockaddr *)&a, &length);
  setsockopt(six, IPPROTO_IPV6, IPV6_V6ONLY, &only, sizeof only);
  setsockopt(six, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
  struct sockaddr_in6 b = { .sin6_family = AF_INET6, .sin6_port = a.sin_port };
  int bound6 = bind(six, (struct sockaddr *)&b, sizeof b);
  int failed = bound6 < 0 && errno == EADDRINUSE;
  int listening = bound6 == 0 ? listen(six, 1) : -1;
  printf("v6only %d: %d, second bind %d, in use %d, listens %d\n", only, bound4, bound6, failed, listening);
  close(four); close(six);
}
int main(void) { pair(1); pair(0); return 0; }
