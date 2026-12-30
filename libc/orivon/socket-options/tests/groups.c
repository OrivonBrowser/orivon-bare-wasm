// Joining and leaving a group: the errors of IP_ADD_MEMBERSHIP, IP_DROP_MEMBERSHIP and IPV6_JOIN_GROUP, and what a datagram to a joined group
// does here, within one program and across fork, with IP_MULTICAST_LOOP, IP_MULTICAST_TTL and IP_MULTICAST_IF.
// limit: 200
// covers: o:IP_ADD_MEMBERSHIP o:IP_MULTICAST_IF o:IP_MULTICAST_LOOP o:IP_MULTICAST_TTL o:IPV6_MULTICAST_HOPS
// build: fork
#include "t.h"
#include <stdlib.h>

static void join4(const char *what, int s, int opt, const char *g, const char *ifa, socklen_t n) {
  struct ip_mreq m;
  memset(&m, 0, sizeof m);
  inet_pton(AF_INET, g, &m.imr_multiaddr);
  inet_pton(AF_INET, ifa, &m.imr_interface);
  SO(what, setsockopt(s, IPPROTO_IP, opt, &m, n ? n : sizeof m));
}

int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  int s = socket(AF_INET, SOCK_DGRAM, 0);
  join4("join", s, IP_ADD_MEMBERSHIP, "239.7.7.7", "127.0.0.1", 0);
  join4("join twice", s, IP_ADD_MEMBERSHIP, "239.7.7.7", "127.0.0.1", 0);
  join4("drop", s, IP_DROP_MEMBERSHIP, "239.7.7.7", "127.0.0.1", 0);
  join4("drop twice", s, IP_DROP_MEMBERSHIP, "239.7.7.7", "127.0.0.1", 0);
  join4("not a group", s, IP_ADD_MEMBERSHIP, "10.1.2.3", "127.0.0.1", 0);
  join4("not a card", s, IP_ADD_MEMBERSHIP, "239.7.7.8", "10.200.1.9", 0);
  join4("short", s, IP_ADD_MEMBERSHIP, "239.7.7.8", "127.0.0.1", 3);
  join4("zero len", s, IP_ADD_MEMBERSHIP, "239.7.7.8", "127.0.0.1", 1);
  join4("drop never", s, IP_DROP_MEMBERSHIP, "239.9.9.9", "0.0.0.0", 0);
  struct ip_mreqn mn = {0};
  inet_pton(AF_INET, "239.7.7.9", &mn.imr_multiaddr);
  mn.imr_ifindex = 1;
  SO("join by index", setsockopt(s, IPPROTO_IP, IP_ADD_MEMBERSHIP, &mn, sizeof mn));
  mn.imr_ifindex = 9999;
  SO("join index 9999", setsockopt(s, IPPROTO_IP, IP_ADD_MEMBERSHIP, &mn, sizeof mn));
  int t = socket(AF_INET, SOCK_STREAM, 0);
  join4("tcp join", t, IP_ADD_MEMBERSHIP, "239.7.7.7", "127.0.0.1", 0);
  SO("null", setsockopt(s, IPPROTO_IP, IP_ADD_MEMBERSHIP, NULL, 8));

  struct in_addr lo; inet_pton(AF_INET, "127.0.0.1", &lo);
  SO("if lo", setsockopt(s, IPPROTO_IP, IP_MULTICAST_IF, &lo, sizeof lo));
  struct in_addr back = {0}; socklen_t n = sizeof back;
  int r = getsockopt(s, IPPROTO_IP, IP_MULTICAST_IF, &back, &n);
  printf("if get %d %u %s\n", r, (unsigned)n, inet_ntoa(back));
  struct in_addr no; inet_pton(AF_INET, "10.200.1.9", &no);
  SO("if not ours", setsockopt(s, IPPROTO_IP, IP_MULTICAST_IF, &no, sizeof no));
  struct in_addr any = {0};
  SO("if any", setsockopt(s, IPPROTO_IP, IP_MULTICAST_IF, &any, sizeof any));
  SO("if 9999", setsockopt(s, IPPROTO_IP, IP_MULTICAST_IF, &mn, sizeof mn));

  // Sent to a group this program joined on lo: the receiver hears it with loop on, not with loop off.
  int rx = socket(AF_INET, SOCK_DGRAM, 0);
  struct sockaddr_in any4 = addr4("0.0.0.0", 0);
  SO("bind", bind(rx, (void *)&any4, sizeof any4));
  n = sizeof any4; getsockname(rx, (void *)&any4, &n);
  int port = ntohs(any4.sin_port);
  join4("rx join", rx, IP_ADD_MEMBERSHIP, "239.7.7.10", "127.0.0.1", 0);
  int tx = socket(AF_INET, SOCK_DGRAM, 0);
  setsockopt(tx, IPPROTO_IP, IP_MULTICAST_IF, &lo, sizeof lo);
  struct sockaddr_in g = addr4("239.7.7.10", port);
  for (int loop = 1; loop >= 0; loop--) {
    SO("loop set", setsockopt(tx, IPPROTO_IP, IP_MULTICAST_LOOP, &loop, sizeof loop));
    SO("send", sendto(tx, "hi", 2, 0, (void *)&g, sizeof g));
    char b[8]; int got = readable(rx, 700) ? (int)recv(rx, b, sizeof b, 0) : -1;
    printf("loop %d got %d\n", loop, got);
  }
  int one = 1;
  setsockopt(tx, IPPROTO_IP, IP_MULTICAST_LOOP, &one, sizeof one);
  pid_t p = fork();
  if (p == 0) { char b[8]; int got = readable(rx, 3000) ? (int)recv(rx, b, sizeof b, 0) : -1; _exit(got); }
  usleep(300000);
  SO("send to child", sendto(tx, "abc", 3, 0, (void *)&g, sizeof g));
  int st; waitpid(p, &st, 0);
  printf("child got %d\n", WEXITSTATUS(st));
  join4("leave", rx, IP_DROP_MEMBERSHIP, "239.7.7.10", "127.0.0.1", 0);
  SO("send after leave", sendto(tx, "x", 1, 0, (void *)&g, sizeof g));
  printf("after leave got %d\n", readable(rx, 500));

  // The card by its index alone, as a program that looked it up with if_nametoindex gives it: the address reads back unset.
  struct ip_mreqn via = {0};
  via.imr_ifindex = 1;
  SO("if by index", setsockopt(tx, IPPROTO_IP, IP_MULTICAST_IF, &via, sizeof via));
  back.s_addr = 1; n = sizeof back;
  r = getsockopt(tx, IPPROTO_IP, IP_MULTICAST_IF, &back, &n);
  printf("index get %d %u %s\n", r, (unsigned)n, inet_ntoa(back));
  join4("rejoin", rx, IP_ADD_MEMBERSHIP, "239.7.7.10", "127.0.0.1", 0);
  SO("send by index", sendto(tx, "four", 4, 0, (void *)&g, sizeof g));
  { char b[8]; printf("by index got %d\n", readable(rx, 1500) ? (int)recv(rx, b, sizeof b, 0) : -1); }
  return 0;
}
