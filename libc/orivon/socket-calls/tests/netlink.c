// linux: no, the links and addresses listed are the host's own
#include "t.h"
#include <linux/netlink.h>
#include <linux/rtnetlink.h>

static void dump(int s, int type) {
  struct { struct nlmsghdr h; struct rtgenmsg g; } q = {{NLMSG_LENGTH(sizeof(struct rtgenmsg)), type, NLM_F_REQUEST | NLM_F_DUMP, 7, 0}, {AF_UNSPEC}};
  struct sockaddr_nl k = {AF_NETLINK};
  R("ask", sendto(s, &q, q.h.nlmsg_len, 0, SA(&k), sizeof k));
  static char buf[16384];
  for (;;) {
    ssize_t n = recv(s, buf, sizeof buf, 0);
    if (n <= 0) { R("recv", n); return; }
    for (struct nlmsghdr *h = (void *)buf; NLMSG_OK(h, n); h = NLMSG_NEXT(h, n)) {
      if (h->nlmsg_type == NLMSG_DONE) { puts("done"); return; }
      if (h->nlmsg_type == NLMSG_ERROR) { struct nlmsgerr *e = NLMSG_DATA(h); printf("error %s\n", en(-e->error)); return; }
      int len = 0;
      struct rtattr *a = 0;
      if (h->nlmsg_type == RTM_NEWLINK) { struct ifinfomsg *m = NLMSG_DATA(h); len = h->nlmsg_len - NLMSG_LENGTH(sizeof *m); a = IFLA_RTA(m);
        for (; RTA_OK(a, len); a = RTA_NEXT(a, len)) if (a->rta_type == IFLA_IFNAME) printf("link %d %s up %d loopback %d\n", m->ifi_index, (char *)RTA_DATA(a), !!(m->ifi_flags & 1), !!(m->ifi_flags & 8)); }
      else if (h->nlmsg_type == RTM_NEWADDR) { struct ifaddrmsg *m = NLMSG_DATA(h); len = h->nlmsg_len - NLMSG_LENGTH(sizeof *m); a = IFA_RTA(m);
        if (m->ifa_index == 1) printf("address on lo: family %d prefix %d\n", m->ifa_family == AF_INET ? 4 : 6, m->ifa_prefixlen); }
      else if (h->nlmsg_type == RTM_NEWROUTE) { struct rtmsg *m = NLMSG_DATA(h); if (m->rtm_dst_len == 0) puts("a default route"); }
      else printf("type %d\n", h->nlmsg_type);
    }
  }
}

int main(void) {
  int s = socket(AF_NETLINK, SOCK_RAW, NETLINK_ROUTE);
  OK("netlink", s);
  int d = socket(AF_ROUTE, SOCK_DGRAM, NETLINK_ROUTE);
  OK("route", d);
  R("another protocol", socket(AF_NETLINK, SOCK_RAW, 9));
  struct sockaddr_nl me = {AF_NETLINK};
  R("bind", bind(s, SA(&me), sizeof me));
  socklen_t n = sizeof me;
  R("name", getsockname(s, SA(&me), &n));
  printf("len %d family %d pid set %d\n", (int)n, me.nl_family == AF_NETLINK, me.nl_pid != 0);
  dump(s, RTM_GETLINK);
  dump(s, RTM_GETADDR);
  return 0;
}
