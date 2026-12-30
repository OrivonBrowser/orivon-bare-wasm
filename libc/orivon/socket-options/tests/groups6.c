// IPV6_JOIN_GROUP and IPV6_LEAVE_GROUP: joining, leaving and what each refuses. Apart from groups.c: it needs a computer with IPv6.
// limit: 60
// covers: o:IPV6_JOIN_GROUP
#include "t.h"

int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  int u = socket(AF_INET6, SOCK_DGRAM, 0);
  struct ipv6_mreq m6 = {0};
  inet_pton(AF_INET6, "ff15::77", &m6.ipv6mr_multiaddr);
  SO("v6 join", setsockopt(u, IPPROTO_IPV6, IPV6_JOIN_GROUP, &m6, sizeof m6));
  SO("v6 join twice", setsockopt(u, IPPROTO_IPV6, IPV6_JOIN_GROUP, &m6, sizeof m6));
  SO("v6 leave", setsockopt(u, IPPROTO_IPV6, IPV6_LEAVE_GROUP, &m6, sizeof m6));
  SO("v6 leave twice", setsockopt(u, IPPROTO_IPV6, IPV6_LEAVE_GROUP, &m6, sizeof m6));
  SO("v6 short", setsockopt(u, IPPROTO_IPV6, IPV6_JOIN_GROUP, &m6, 4));
  m6.ipv6mr_interface = 9999;
  SO("v6 join index 9999", setsockopt(u, IPPROTO_IPV6, IPV6_JOIN_GROUP, &m6, sizeof m6));
  m6.ipv6mr_interface = 0;
  inet_pton(AF_INET6, "fe80::1", &m6.ipv6mr_multiaddr);
  SO("v6 not a group", setsockopt(u, IPPROTO_IPV6, IPV6_JOIN_GROUP, &m6, sizeof m6));
  int u4 = socket(AF_INET, SOCK_DGRAM, 0);
  inet_pton(AF_INET6, "ff15::77", &m6.ipv6mr_multiaddr);
  SO("v6 join on v4", setsockopt(u4, IPPROTO_IPV6, IPV6_JOIN_GROUP, &m6, sizeof m6));
  return 0;
}
