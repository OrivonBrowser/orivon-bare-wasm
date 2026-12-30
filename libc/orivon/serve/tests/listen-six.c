// A server takes every address getaddrinfo(NULL) gives, as memcached does: an IPv6-only listener on [::] or [::1] starts
// wherever socket(AF_INET6) did, also on a computer whose own network has no IPv6.
// covers: f:listen f:bind o:IPV6_V6ONLY
#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static int listens (int type, const struct in6_addr *at) {
  int s = socket(AF_INET6, type, 0), one = 1;
  if (s < 0) return errno == EAFNOSUPPORT ? 1 : 0;
  setsockopt(s, IPPROTO_IPV6, IPV6_V6ONLY, &one, sizeof one);
  struct sockaddr_in6 a = { .sin6_family = AF_INET6, .sin6_addr = *at };
  int r = bind(s, (void *) &a, sizeof a);
  if (r && errno == EADDRNOTAVAIL) { close(s); return 1; }
  if (!r && type == SOCK_STREAM) r = listen(s, 5);
  if (r) printf("errno %s\n", strerror(errno));
  close(s);
  return !r;
}

int main (void) {
  // The same calls over IPv4, which every computer has.
  struct sockaddr_in four = { .sin_family = AF_INET };
  int v4 = socket(AF_INET, SOCK_STREAM, 0);
  printf("tcp ipv4 %d\n", !bind(v4, (void *) &four, sizeof four) && !listen(v4, 5));
  printf("tcp any %d\n", listens(SOCK_STREAM, &in6addr_any));
  printf("tcp loopback %d\n", listens(SOCK_STREAM, &in6addr_loopback));
  printf("udp any %d\n", listens(SOCK_DGRAM, &in6addr_any));
  printf("udp loopback %d\n", listens(SOCK_DGRAM, &in6addr_loopback));
  return 0;
}
