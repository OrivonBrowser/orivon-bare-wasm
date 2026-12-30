// What recvmsg tells beside a datagram of this computer: address, hop limit and class as asked, on IPv4 and IPv6, and when the room is too small.
// limit: 200
// covers: o:IP_PKTINFO o:IP_RECVTTL o:IP_RECVTOS o:IP_ORIGDSTADDR o:IP_RECVORIGDSTADDR o:IP_TTL o:IP_TOS
#include "t.h"
#ifndef FAMILY
#define FAMILY 0
#endif
#ifndef IPV6_RECVORIGDSTADDR
#define IPV6_RECVORIGDSTADDR 74
#define IPV6_ORIGDSTADDR 74
#endif
#ifndef IP_RECVORIGDSTADDR
#define IP_RECVORIGDSTADDR 20
#define IP_ORIGDSTADDR 20
#endif

static void get(const char *what, int s, int room) {
  if (!readable(s, 2000)) { printf("%s nothing\n", what); return; }
  char data[16], ctl[512];
  struct sockaddr_storage from;
  struct iovec io = {data, sizeof data};
  struct msghdr m = {0};
  m.msg_name = &from; m.msg_namelen = sizeof from; m.msg_iov = &io; m.msg_iovlen = 1;
  m.msg_control = ctl; m.msg_controllen = room;
  int n = recvmsg(s, &m, 0);
  printf("%s n %d ctrunc %d trunc %d", what, n, !!(m.msg_flags & MSG_CTRUNC), !!(m.msg_flags & MSG_TRUNC));
  int count = 0;
  char lines[8][80];
  for (struct cmsghdr *c = CMSG_FIRSTHDR(&m); c && count < 8; c = CMSG_NXTHDR(&m, c)) {
    char *o = lines[count++], a[64] = "";
    unsigned char *d = CMSG_DATA(c);
    int len = c->cmsg_len - CMSG_LEN(0);
    if (c->cmsg_level == IPPROTO_IP && c->cmsg_type == IP_PKTINFO && len >= (int)sizeof(struct in_pktinfo)) {
      struct in_pktinfo p; memcpy(&p, d, sizeof p); inet_ntop(AF_INET, &p.ipi_addr, a, sizeof a);
      snprintf(o, 80, "pktinfo if %d addr %s", p.ipi_ifindex > 0, a);
    } else if (c->cmsg_level == IPPROTO_IPV6 && c->cmsg_type == IPV6_PKTINFO && len >= (int)sizeof(struct in6_pktinfo)) {
      struct in6_pktinfo p; memcpy(&p, d, sizeof p); inet_ntop(AF_INET6, &p.ipi6_addr, a, sizeof a);
      snprintf(o, 80, "pktinfo6 if %d addr %s", p.ipi6_ifindex > 0, a);
    } else if ((c->cmsg_level == IPPROTO_IP && c->cmsg_type == IP_ORIGDSTADDR) || (c->cmsg_level == IPPROTO_IPV6 && c->cmsg_type == IPV6_ORIGDSTADDR)) {
      struct sockaddr_in *v = (void *)d;
      if (c->cmsg_level == IPPROTO_IP) inet_ntop(AF_INET, &v->sin_addr, a, sizeof a);
      else inet_ntop(AF_INET6, &((struct sockaddr_in6 *)(void *)d)->sin6_addr, a, sizeof a);
      snprintf(o, 80, "origdst %s len %d port %d", a, len, ntohs(v->sin_port) > 0);
    } else {
      int v = 0; memcpy(&v, d, len < 4 ? len : 4);
      snprintf(o, 80, "level %d type %d len %d val %d", c->cmsg_level, c->cmsg_type, len, v);
    }
  }
  // The order of control messages is the kernel's own; they are printed sorted.
  for (int i = 0; i < count; i++)
    for (int j = i + 1; j < count; j++)
      if (strcmp(lines[j], lines[i]) < 0) { char t[80]; strcpy(t, lines[i]); strcpy(lines[i], lines[j]); strcpy(lines[j], t); }
  for (int i = 0; i < count; i++) printf(" [%s]", lines[i]);
  printf("\n");
}

#define ON(s, l, o, v) do { int v_ = v; SO(#o, setsockopt(s, l, o, &v_, sizeof v_)); } while (0)

int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  for (int six = FAMILY; six == FAMILY; six++) {
    int port, p2;
    int fam = six ? AF_INET6 : AF_INET;
    int rx = bound(fam, SOCK_DGRAM, &port), tx = bound(fam, SOCK_DGRAM, &p2);
    struct sockaddr_in a4 = addr4("127.0.0.1", port);
    struct sockaddr_in6 a6 = addr6("::1", port);
    struct sockaddr *to = six ? (void *)&a6 : (void *)&a4;
    socklen_t tl = six ? sizeof a6 : sizeof a4;
    SO("send", sendto(tx, "none", 4, 0, to, tl));
    get("asked nothing", rx, 512);
    if (six) {
      ON(rx, IPPROTO_IPV6, IPV6_RECVPKTINFO, 1); ON(rx, IPPROTO_IPV6, IPV6_RECVHOPLIMIT, 1); ON(rx, IPPROTO_IPV6, IPV6_RECVTCLASS, 1);
    } else {
      ON(rx, IPPROTO_IP, IP_PKTINFO, 1); ON(rx, IPPROTO_IP, IP_RECVTTL, 1); ON(rx, IPPROTO_IP, IP_RECVTOS, 1);
    }
    sendto(tx, "one", 3, 0, to, tl);
    get("all", rx, 512);
    if (six) { ON(tx, IPPROTO_IPV6, IPV6_UNICAST_HOPS, 9); ON(tx, IPPROTO_IPV6, IPV6_TCLASS, 0x20); }
    else { ON(tx, IPPROTO_IP, IP_TTL, 9); ON(tx, IPPROTO_IP, IP_TOS, 0x20); }
    sendto(tx, "two", 3, 0, to, tl);
    get("set", rx, 512);
    sendto(tx, "tri", 3, 0, to, tl);
    get("room 0", rx, 0);
    sendto(tx, "for", 3, 0, to, tl);
    get("room 8", rx, 8);
    if (six) ON(rx, IPPROTO_IPV6, IPV6_RECVORIGDSTADDR, 1); else ON(rx, IPPROTO_IP, IP_RECVORIGDSTADDR, 1);
    sendto(tx, "five", 4, 0, to, tl);
    get("origdst", rx, 512);
    // Peeked, the same is told again.
    sendto(tx, "six", 3, 0, to, tl);
    if (readable(rx, 2000)) { char b[8]; struct iovec io = {b, sizeof b}; char ctl[512]; struct msghdr m = {0}; m.msg_iov = &io; m.msg_iovlen = 1; m.msg_control = ctl; m.msg_controllen = sizeof ctl;
      int n = recvmsg(rx, &m, MSG_PEEK); printf("peek n %d control %d\n", n, m.msg_controllen > 0); }
    get("after peek", rx, 512);
    close(rx); close(tx);
  }
  return 0;
}
