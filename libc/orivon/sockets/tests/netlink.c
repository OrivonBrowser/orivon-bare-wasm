// NETLINK_ROUTE as programs ask it: a dump of links and of addresses, and a single link by its index.
#include <arpa/inet.h>
#include <linux/netlink.h>
#include <linux/rtnetlink.h>
#include "common.h"

static int dump(int fd, int type, int family) {
  struct { struct nlmsghdr h; struct rtgenmsg g; } request;
  memset(&request, 0, sizeof request);
  request.h.nlmsg_len = NLMSG_LENGTH(sizeof request.g);
  request.h.nlmsg_type = type;
  request.h.nlmsg_flags = NLM_F_REQUEST | NLM_F_DUMP;
  request.h.nlmsg_seq = 41;
  request.g.rtgen_family = family;
  struct sockaddr_nl kernel = { 0 };
  kernel.nl_family = AF_NETLINK;
  return sendto(fd, &request, request.h.nlmsg_len, 0, (struct sockaddr *)&kernel, sizeof kernel) < 0;
}

int main(void) {
  int fd = socket(AF_NETLINK, SOCK_RAW | SOCK_CLOEXEC, NETLINK_ROUTE);
  struct sockaddr_nl own = { 0 };
  own.nl_family = AF_NETLINK;
  RESULT(bind(fd, (struct sockaddr *)&own, sizeof own));
  socklen_t n = sizeof own;
  getsockname(fd, (struct sockaddr *)&own, &n);
  printf("port id %d length %d\n", own.nl_pid != 0, (int)n);
  static const int kinds[2] = { RTM_GETLINK, RTM_GETADDR };
  for (int k = 0; k < 2; k++) {
    dump(fd, kinds[k], AF_UNSPEC);
    int done = 0, lo = 0, loopback4 = 0, more = 0;
    while (!done) {
      long size = recv(fd, 0, 0, MSG_PEEK | MSG_TRUNC);
      if (size <= 0) { printf("recv %s\n", err()); return 1; }
      char *buffer = malloc(size);
      int got = recv(fd, buffer, size, 0);
      for (struct nlmsghdr *h = (struct nlmsghdr *)buffer; NLMSG_OK(h, got); h = NLMSG_NEXT(h, got)) {
        if (h->nlmsg_type == NLMSG_DONE) { done = 1; break; }
        if (h->nlmsg_type == NLMSG_ERROR) { printf("error\n"); return 1; }
        more += h->nlmsg_seq == 41 && (h->nlmsg_flags & NLM_F_MULTI) && h->nlmsg_pid == own.nl_pid;
        if (h->nlmsg_type == RTM_NEWLINK) {
          struct ifinfomsg *info = NLMSG_DATA(h);
          int room = IFLA_PAYLOAD(h);
          for (struct rtattr *a = IFLA_RTA(info); RTA_OK(a, room); a = RTA_NEXT(a, room))
            if (a->rta_type == IFLA_IFNAME && !strcmp(RTA_DATA(a), "lo"))
              lo = info->ifi_index == 1 && (info->ifi_flags & 0x8) != 0 && info->ifi_type == 772;
        } else if (h->nlmsg_type == RTM_NEWADDR) {
          struct ifaddrmsg *info = NLMSG_DATA(h);
          int room = IFA_PAYLOAD(h);
          for (struct rtattr *a = IFA_RTA(info); RTA_OK(a, room); a = RTA_NEXT(a, room)) {
            if (info->ifa_family == AF_INET && a->rta_type == IFA_LOCAL) {
              unsigned char *b = RTA_DATA(a);
              loopback4 |= b[0] == 127 && info->ifa_prefixlen == 8 && info->ifa_index == 1 && info->ifa_scope == RT_SCOPE_HOST;
            }
          }
        }
      }
      free(buffer);
    }
    if (k == 0) printf("links: lo %d, several %d\n", lo, more > 0);
    else printf("addresses: loopback %d, several %d\n", loopback4, more > 0);
  }
  struct { struct nlmsghdr h; struct ifinfomsg i; } one = { 0 };
  one.h.nlmsg_len = sizeof one;
  one.h.nlmsg_type = RTM_GETLINK;
  one.h.nlmsg_flags = NLM_F_REQUEST;
  one.i.ifi_index = 1;
  RESULT(send(fd, &one, sizeof one, 0) > 0);
  char answer[4096];
  long got = recv(fd, answer, sizeof answer, 0);
  struct nlmsghdr *h = (struct nlmsghdr *)answer;
  printf("one link %d type %d\n", got > 0, h->nlmsg_type == RTM_NEWLINK);
  one.i.ifi_index = 999;
  send(fd, &one, sizeof one, 0);
  got = recv(fd, answer, sizeof answer, 0);
  struct nlmsgerr *error = NLMSG_DATA(h);
  printf("no such link %d %d\n", h->nlmsg_type == NLMSG_ERROR, error->error == -ENODEV);
  RESULT(socket(AF_NETLINK, SOCK_STREAM, 0));
  int uevent = socket(AF_NETLINK, SOCK_DGRAM, 15);
  struct sockaddr_nl group = { 0 };
  group.nl_family = AF_NETLINK;
  group.nl_groups = 1;
  RESULT(bind(uevent, (struct sockaddr *)&group, sizeof group));
  RESULT(recv(uevent, answer, sizeof answer, MSG_DONTWAIT));
  return 0;
}
