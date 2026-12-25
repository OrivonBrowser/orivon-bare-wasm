// A server listens on 0.0.0.0 and on [::] with IPV6_V6ONLY at one port, as Redis, Valkey and nginx do.
// linux: no, this computer has no IPv6 (the expected lines follow ipv6(7): IPV6_V6ONLY keeps a `::` socket out of IPv4)
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static int serve(int family, int port, int only) {
  int fd = socket(family, SOCK_STREAM, 0), on = 1;
  setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);
  int got;
  if (family == AF_INET6) {
    setsockopt(fd, IPPROTO_IPV6, IPV6_V6ONLY, &only, sizeof only);
    struct sockaddr_in6 at = {.sin6_family = AF_INET6, .sin6_port = htons(port)};
    got = bind(fd, (void *)&at, sizeof at);
  } else {
    struct sockaddr_in at = {.sin_family = AF_INET, .sin_port = htons(port)};
    got = bind(fd, (void *)&at, sizeof at);
  }
  if (got || listen(fd, 4)) {
    int why = errno;
    close(fd);
    return -why;
  }
  return fd;
}

static void reach(int family, int port, int server, const char *what) {
  int fd = socket(family, SOCK_STREAM, 0), got;
  if (family == AF_INET6) {
    struct sockaddr_in6 at = {.sin6_family = AF_INET6, .sin6_port = htons(port), .sin6_addr = IN6ADDR_LOOPBACK_INIT};
    got = connect(fd, (void *)&at, sizeof at);
  } else {
    struct sockaddr_in at = {.sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
    got = connect(fd, (void *)&at, sizeof at);
  }
  int peer = got ? -1 : accept(server, 0, 0);
  printf("%s: %s\n", what, peer >= 0 ? "reached" : strerror(errno));
  close(peer);
  close(fd);
}

int main(void) {
  int port = 28761;
  int four = serve(AF_INET, port, 0), six = serve(AF_INET6, port, 1);
  printf("v4 then v6 only: %s %s\n", four >= 0 ? "listens" : strerror(-four), six >= 0 ? "listens" : strerror(-six));
  reach(AF_INET, port, four, "to 127.0.0.1");
  reach(AF_INET6, port, six, "to ::1");
  close(four), close(six);

  port = 28762;
  six = serve(AF_INET6, port, 1), four = serve(AF_INET, port, 0);
  printf("v6 only then v4: %s %s\n", six >= 0 ? "listens" : strerror(-six), four >= 0 ? "listens" : strerror(-four));
  reach(AF_INET, port, four, "to 127.0.0.1");
  reach(AF_INET6, port, six, "to ::1");
  close(four), close(six);

  port = 28763;
  four = serve(AF_INET, port, 0), six = serve(AF_INET6, port, 0);
  printf("v4 then both: %s\n", six >= 0 ? "listens" : strerror(-six));
  return 0;
}
