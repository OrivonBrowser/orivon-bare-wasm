// The loopback card's IPv6 address in getifaddrs. Apart from cards.c: it needs a computer with IPv6.
// limit: 60
// covers: f:getifaddrs
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>

int main(void) {
  struct ifaddrs *a = NULL;
  printf("getifaddrs %d\n", getifaddrs(&a));
  for (struct ifaddrs *p = a; p; p = p->ifa_next) {
    if (strcmp(p->ifa_name, "lo") || !p->ifa_addr || p->ifa_addr->sa_family != AF_INET6) continue;
    char s[64] = "", m[64] = "";
    inet_ntop(AF_INET6, &((struct sockaddr_in6 *)p->ifa_addr)->sin6_addr, s, sizeof s);
    if (p->ifa_netmask) inet_ntop(AF_INET6, &((struct sockaddr_in6 *)p->ifa_netmask)->sin6_addr, m, sizeof m);
    printf("lo inet6 flags up %d loopback %d running %d broadcast %d %s/%s scope %u\n", !!(p->ifa_flags & IFF_UP), !!(p->ifa_flags & IFF_LOOPBACK),
      !!(p->ifa_flags & IFF_RUNNING), !!(p->ifa_flags & IFF_BROADCAST), s, m, ((struct sockaddr_in6 *)p->ifa_addr)->sin6_scope_id);
  }
  freeifaddrs(a);
  return 0;
}
