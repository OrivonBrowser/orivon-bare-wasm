// netlink: the route listings answer, the uevent socket is silent, other families are refused.
// build: fork
// covers: l:12
#include "common.h"
#include <ifaddrs.h>
#include <linux/netlink.h>
#include <linux/rtnetlink.h>
#include <net/if.h>
#include <sys/socket.h>
#include <poll.h>

static int dump(int s, int type) {
  struct { struct nlmsghdr h; struct rtgenmsg g; } q = {{sizeof q, type, NLM_F_REQUEST | NLM_F_DUMP, 1, 0}, {AF_UNSPEC}};
  if (send(s, &q, sizeof q, 0) != sizeof q) return -1;
  static char b[65536];
  int count = 0;
  for (;;) {
    ssize_t n = recv(s, b, sizeof b, 0);
    if (n <= 0) return -2;
    for (struct nlmsghdr *h = (void *)b; NLMSG_OK(h, n); h = NLMSG_NEXT(h, n)) {
      if (h->nlmsg_type == NLMSG_DONE) return count;
      if (h->nlmsg_type == NLMSG_ERROR) return -3;
      count++;
    }
  }
}
int main(void) {
  int s = socket(AF_NETLINK, SOCK_RAW, NETLINK_ROUTE);
  printf("route socket %d\n", s >= 0);
  struct sockaddr_nl a = {AF_NETLINK, 0, 0, 0};
  SAY("bind", bind(s, (void *)&a, sizeof a));
  SAY("links some", dump(s, RTM_GETLINK) > 0);
  SAY("addresses some", dump(s, RTM_GETADDR) > 0);
  SAY("routes answered", dump(s, RTM_GETROUTE) >= 0);
  close(s);
  int u = socket(AF_NETLINK, SOCK_DGRAM, NETLINK_KOBJECT_UEVENT);
  printf("uevent socket %d\n", u >= 0);
  a.nl_groups = 1;
  SAY("bind to the events", bind(u, (void *)&a, sizeof a));
  char b[512];
  SAY("nothing to read", recv(u, b, sizeof b, MSG_DONTWAIT));
  struct pollfd p = {u, POLLIN, 0};
  SAY("poll is quiet", poll(&p, 1, 100));
  close(u);
  struct ifaddrs *l = 0;
  SAY("getifaddrs", getifaddrs(&l));
  int lo = 0;
  for (struct ifaddrs *i = l; i; i = i->ifa_next) lo |= !strcmp(i->ifa_name, "lo");
  printf("loopback listed %d\n", lo);
  freeifaddrs(l);
  printf("lo has an index %d\n", if_nametoindex("lo") > 0);
  return 0;
}
