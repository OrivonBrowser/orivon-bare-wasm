// covers: f:socket f:setsockopt f:getsockopt f:ioctl f:connect f:sockatmark f:isastream o:AF_APPLETALK o:AF_ATMPVC o:AF_ATMSVC o:AF_BLUETOOTH o:AF_KCM o:AF_PPPOX o:AF_QIPCRTR o:AF_SMC o:AF_VSOCK o:AF_INET o:SO_ATTACH_FILTER o:UDP_ENCAP f:listen w:sock_open w:sock_connect w:sock_bind w:sock_join_multicast_v4 w:sock_leave_multicast_v4 w:sock_join_multicast_v6 w:sock_leave_multicast_v6
// linux: no, it holds the sentences of the support table where the host differs from Linux
#include "t.h"
#include <netinet/udp.h>
int isastream(int);

struct sock_filter_ { unsigned short code; unsigned char jt, jf; unsigned int k; };
struct sock_fprog_ { unsigned short len; struct sock_filter_ *filter; };

int main(void) {
  const char *names[] = {"APPLETALK", "ATMPVC", "ATMSVC", "BLUETOOTH", "KCM", "PPPOX", "QIPCRTR", "SMC", "VSOCK", "PACKET", "CAN", "ALG", "IPX", "X25", "AX25"};
  int families[] = {AF_APPLETALK, AF_ATMPVC, AF_ATMSVC, AF_BLUETOOTH, AF_KCM, AF_PPPOX, AF_QIPCRTR, AF_SMC, AF_VSOCK, AF_PACKET, AF_CAN, AF_ALG, AF_IPX, AF_X25, AF_AX25};
  for (unsigned i = 0; i < sizeof families / sizeof *families; i++) {
    errno = 0;
    int s = socket(families[i], SOCK_DGRAM, 0);
    int d = errno;
    errno = 0;
    int t = socket(families[i], SOCK_STREAM, 0);
    printf("%s: %s %s\n", names[i], s < 0 ? en(d) : "ok", t < 0 ? en(errno) : "ok");
  }
  R("raw socket", socket(AF_INET, SOCK_RAW, IPPROTO_ICMP));
  R("sctp", socket(AF_INET, SOCK_STREAM, 132));
  R("family 999", socket(999, SOCK_STREAM, 0));
  R("family -1", socket(-1, SOCK_STREAM, 0));
  R("type 77", socket(AF_INET, 77, 0));
  R("udp stream", socket(AF_INET, SOCK_STREAM, IPPROTO_UDP));

  int u = socket(AF_INET, SOCK_DGRAM, 0), t = socket(AF_INET, SOCK_STREAM, 0);
  struct sock_filter_ code[] = {{6, 0, 0, 0xffff}};
  struct sock_fprog_ prog = {1, code};
  R("attach filter", setsockopt(u, SOL_SOCKET, SO_ATTACH_FILTER, &prog, sizeof prog));
  R("socket still works", geti(u, SOL_SOCKET, SO_TYPE) > 0);
  R("encap on", setsockopt(u, IPPROTO_UDP, UDP_ENCAP, &(int){2}, 4));
  R("sockatmark", sockatmark(t));
  R("isastream socket", isastream(t));
  R("isastream stdout", isastream(1));
  R("isastream bad", isastream(999));
  int v = 0;
  R("unanswered ioctl", ioctl(t, 0x8970 + 500, &v));

  struct ip_mreq m = {0};
  inet_pton(AF_INET, "224.0.0.251", &m.imr_multiaddr);
  R("join v4", setsockopt(u, IPPROTO_IP, IP_ADD_MEMBERSHIP, &m, sizeof m));
  R("leave v4", setsockopt(u, IPPROTO_IP, IP_DROP_MEMBERSHIP, &m, sizeof m));
  int u6 = socket(AF_INET6, SOCK_DGRAM, 0);
  struct ipv6_mreq m6 = {0};
  inet_pton(AF_INET6, "ff02::fb", &m6.ipv6mr_multiaddr);
  R("join v6", setsockopt(u6, IPPROTO_IPV6, IPV6_JOIN_GROUP, &m6, sizeof m6));
  R("leave v6", setsockopt(u6, IPPROTO_IPV6, IPV6_LEAVE_GROUP, &m6, sizeof m6));

  struct sockaddr_in far = {0};
  far.sin_family = AF_INET;
  far.sin_port = htons(8080);
  inet_pton(AF_INET, "192.0.2.7", &far.sin_addr);
  int b = socket(AF_INET, SOCK_STREAM, 0);
  R("bind a foreign address", bind(b, SA(&far), sizeof far));

  /* the other side sees a port the system chose: the connecting side reads its own as bound */
  int port, l = listener(&port, 4), c = socket(AF_INET, SOCK_STREAM, 0);
  struct sockaddr_in from = lo4(0), to = lo4(port), seen;
  socklen_t n = sizeof seen;
  int probe = socket(AF_INET, SOCK_STREAM, 0);
  bind(probe, SA(&from), sizeof from);
  int chosen = port_of(probe);
  close(probe);
  from = lo4(chosen);
  R("bind the client", bind(c, SA(&from), sizeof from));
  R("connect", connect(c, SA(&to), sizeof to));
  int a = accept(l, SA(&seen), &n);
  OK("accept", a);
  printf("client says the port it bound %d\n", port_of(c) == chosen);
  return 0;
}
