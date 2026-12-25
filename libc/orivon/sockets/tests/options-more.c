// The options sockets/options does not ask: IPv6, and those an ordinary user is refused. What each reads before anything is set,
// what setting it on and off does, and what reads back.
// Left out, where the host answers another errno or refuses what Linux keeps and no program loses by it: SO_PEERNAME,
// IP_PKTOPTIONS, IPV6_2292PKTOPTIONS, IPV6_PKTINFO as a sticky option, IPV6_ADDRFORM, anycast groups, TCP_MD5SIG and
// TCP_ZEROCOPY_RECEIVE; SO_GET_FILTER and IP_MULTICAST_IF, whose errno for a plain int differs.
#include <errno.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <netinet/udp.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include "../../files/tests/errname.h"

#define V(level, name) { level, name, #name }
#define M(level, name) { level, -1, #name }
struct row { int level, name; const char *text; };
static const struct row rows[] = {
#ifdef SO_DEBUG
  V(SOL_SOCKET, SO_DEBUG),
#else
  M(SOL_SOCKET, SO_DEBUG),
#endif
#ifdef SO_MARK
  V(SOL_SOCKET, SO_MARK),
#else
  M(SOL_SOCKET, SO_MARK),
#endif
#ifdef SO_SNDBUFFORCE
  V(SOL_SOCKET, SO_SNDBUFFORCE),
#else
  M(SOL_SOCKET, SO_SNDBUFFORCE),
#endif
#ifdef SO_RCVBUFFORCE
  V(SOL_SOCKET, SO_RCVBUFFORCE),
#else
  M(SOL_SOCKET, SO_RCVBUFFORCE),
#endif
#ifdef SO_BINDTODEVICE
  V(SOL_SOCKET, SO_BINDTODEVICE),
#else
  M(SOL_SOCKET, SO_BINDTODEVICE),
#endif
#ifdef SO_PEERCRED
  V(SOL_SOCKET, SO_PEERCRED),
#else
  M(SOL_SOCKET, SO_PEERCRED),
#endif
#ifdef SO_PEERGROUPS
  V(SOL_SOCKET, SO_PEERGROUPS),
#else
  M(SOL_SOCKET, SO_PEERGROUPS),
#endif
#ifdef SO_PEERSEC
  V(SOL_SOCKET, SO_PEERSEC),
#else
  M(SOL_SOCKET, SO_PEERSEC),
#endif
#ifdef SO_INCOMING_CPU
  V(SOL_SOCKET, SO_INCOMING_CPU),
#else
  M(SOL_SOCKET, SO_INCOMING_CPU),
#endif
#ifdef SO_INCOMING_NAPI_ID
  V(SOL_SOCKET, SO_INCOMING_NAPI_ID),
#else
  M(SOL_SOCKET, SO_INCOMING_NAPI_ID),
#endif
#ifdef SO_DETACH_FILTER
  V(SOL_SOCKET, SO_DETACH_FILTER),
#else
  M(SOL_SOCKET, SO_DETACH_FILTER),
#endif
#ifdef SO_TIMESTAMPING
  V(SOL_SOCKET, SO_TIMESTAMPING),
#else
  M(SOL_SOCKET, SO_TIMESTAMPING),
#endif
#ifdef IP_OPTIONS
  V(IPPROTO_IP, IP_OPTIONS),
#else
  M(IPPROTO_IP, IP_OPTIONS),
#endif
#ifdef IP_RECVRETOPTS
  V(IPPROTO_IP, IP_RECVRETOPTS),
#else
  M(IPPROTO_IP, IP_RECVRETOPTS),
#endif
#ifdef IP_RECVORIGDSTADDR
  V(IPPROTO_IP, IP_RECVORIGDSTADDR),
#else
  M(IPPROTO_IP, IP_RECVORIGDSTADDR),
#endif
#ifdef IP_IPSEC_POLICY
  V(IPPROTO_IP, IP_IPSEC_POLICY),
#else
  M(IPPROTO_IP, IP_IPSEC_POLICY),
#endif
#ifdef IP_XFRM_POLICY
  V(IPPROTO_IP, IP_XFRM_POLICY),
#else
  M(IPPROTO_IP, IP_XFRM_POLICY),
#endif
#ifdef IP_MSFILTER
  V(IPPROTO_IP, IP_MSFILTER),
#else
  M(IPPROTO_IP, IP_MSFILTER),
#endif
#ifdef IP_RECVERR_RFC4884
  V(IPPROTO_IP, IP_RECVERR_RFC4884),
#else
  M(IPPROTO_IP, IP_RECVERR_RFC4884),
#endif
#ifdef IPV6_V6ONLY
  V(IPPROTO_IPV6, IPV6_V6ONLY),
#else
  M(IPPROTO_IPV6, IPV6_V6ONLY),
#endif
#ifdef IPV6_UNICAST_HOPS
  V(IPPROTO_IPV6, IPV6_UNICAST_HOPS),
#else
  M(IPPROTO_IPV6, IPV6_UNICAST_HOPS),
#endif
#ifdef IPV6_MULTICAST_HOPS
  V(IPPROTO_IPV6, IPV6_MULTICAST_HOPS),
#else
  M(IPPROTO_IPV6, IPV6_MULTICAST_HOPS),
#endif
#ifdef IPV6_MULTICAST_LOOP
  V(IPPROTO_IPV6, IPV6_MULTICAST_LOOP),
#else
  M(IPPROTO_IPV6, IPV6_MULTICAST_LOOP),
#endif
#ifdef IPV6_MULTICAST_IF
  V(IPPROTO_IPV6, IPV6_MULTICAST_IF),
#else
  M(IPPROTO_IPV6, IPV6_MULTICAST_IF),
#endif
#ifdef IPV6_MTU_DISCOVER
  V(IPPROTO_IPV6, IPV6_MTU_DISCOVER),
#else
  M(IPPROTO_IPV6, IPV6_MTU_DISCOVER),
#endif
#ifdef IPV6_RECVERR
  V(IPPROTO_IPV6, IPV6_RECVERR),
#else
  M(IPPROTO_IPV6, IPV6_RECVERR),
#endif
#ifdef IPV6_RECVPKTINFO
  V(IPPROTO_IPV6, IPV6_RECVPKTINFO),
#else
  M(IPPROTO_IPV6, IPV6_RECVPKTINFO),
#endif
#ifdef IPV6_RECVHOPLIMIT
  V(IPPROTO_IPV6, IPV6_RECVHOPLIMIT),
#else
  M(IPPROTO_IPV6, IPV6_RECVHOPLIMIT),
#endif
#ifdef IPV6_RECVTCLASS
  V(IPPROTO_IPV6, IPV6_RECVTCLASS),
#else
  M(IPPROTO_IPV6, IPV6_RECVTCLASS),
#endif
#ifdef IPV6_TCLASS
  V(IPPROTO_IPV6, IPV6_TCLASS),
#else
  M(IPPROTO_IPV6, IPV6_TCLASS),
#endif
#ifdef IPV6_DONTFRAG
  V(IPPROTO_IPV6, IPV6_DONTFRAG),
#else
  M(IPPROTO_IPV6, IPV6_DONTFRAG),
#endif
#ifdef IPV6_AUTOFLOWLABEL
  V(IPPROTO_IPV6, IPV6_AUTOFLOWLABEL),
#else
  M(IPPROTO_IPV6, IPV6_AUTOFLOWLABEL),
#endif
#ifdef IPV6_ADDR_PREFERENCES
  V(IPPROTO_IPV6, IPV6_ADDR_PREFERENCES),
#else
  M(IPPROTO_IPV6, IPV6_ADDR_PREFERENCES),
#endif
#ifdef IPV6_MINHOPCOUNT
  V(IPPROTO_IPV6, IPV6_MINHOPCOUNT),
#else
  M(IPPROTO_IPV6, IPV6_MINHOPCOUNT),
#endif
#ifdef IPV6_TRANSPARENT
  V(IPPROTO_IPV6, IPV6_TRANSPARENT),
#else
  M(IPPROTO_IPV6, IPV6_TRANSPARENT),
#endif
#ifdef IPV6_FREEBIND
  V(IPPROTO_IPV6, IPV6_FREEBIND),
#else
  M(IPPROTO_IPV6, IPV6_FREEBIND),
#endif
#ifdef IPV6_UNICAST_IF
  V(IPPROTO_IPV6, IPV6_UNICAST_IF),
#else
  M(IPPROTO_IPV6, IPV6_UNICAST_IF),
#endif
#ifdef IPV6_RECVFRAGSIZE
  V(IPPROTO_IPV6, IPV6_RECVFRAGSIZE),
#else
  M(IPPROTO_IPV6, IPV6_RECVFRAGSIZE),
#endif
#ifdef IPV6_RECVPATHMTU
  V(IPPROTO_IPV6, IPV6_RECVPATHMTU),
#else
  M(IPPROTO_IPV6, IPV6_RECVPATHMTU),
#endif
#ifdef IPV6_RECVDSTOPTS
  V(IPPROTO_IPV6, IPV6_RECVDSTOPTS),
#else
  M(IPPROTO_IPV6, IPV6_RECVDSTOPTS),
#endif
#ifdef IPV6_RECVHOPOPTS
  V(IPPROTO_IPV6, IPV6_RECVHOPOPTS),
#else
  M(IPPROTO_IPV6, IPV6_RECVHOPOPTS),
#endif
#ifdef IPV6_RECVRTHDR
  V(IPPROTO_IPV6, IPV6_RECVRTHDR),
#else
  M(IPPROTO_IPV6, IPV6_RECVRTHDR),
#endif
#ifdef IPV6_MULTICAST_ALL
  V(IPPROTO_IPV6, IPV6_MULTICAST_ALL),
#else
  M(IPPROTO_IPV6, IPV6_MULTICAST_ALL),
#endif
#ifdef IPV6_CHECKSUM
  V(IPPROTO_IPV6, IPV6_CHECKSUM),
#else
  M(IPPROTO_IPV6, IPV6_CHECKSUM),
#endif
#ifdef IPV6_MTU
  V(IPPROTO_IPV6, IPV6_MTU),
#else
  M(IPPROTO_IPV6, IPV6_MTU),
#endif
#ifdef IPV6_ORIGDSTADDR
  V(IPPROTO_IPV6, IPV6_ORIGDSTADDR),
#else
  M(IPPROTO_IPV6, IPV6_ORIGDSTADDR),
#endif
#ifdef IPV6_ROUTER_ALERT
  V(IPPROTO_IPV6, IPV6_ROUTER_ALERT),
#else
  M(IPPROTO_IPV6, IPV6_ROUTER_ALERT),
#endif
#ifdef IPV6_2292DSTOPTS
  V(IPPROTO_IPV6, IPV6_2292DSTOPTS),
#else
  M(IPPROTO_IPV6, IPV6_2292DSTOPTS),
#endif
#ifdef IPV6_2292HOPLIMIT
  V(IPPROTO_IPV6, IPV6_2292HOPLIMIT),
#else
  M(IPPROTO_IPV6, IPV6_2292HOPLIMIT),
#endif
#ifdef IPV6_2292HOPOPTS
  V(IPPROTO_IPV6, IPV6_2292HOPOPTS),
#else
  M(IPPROTO_IPV6, IPV6_2292HOPOPTS),
#endif
#ifdef IPV6_2292PKTINFO
  V(IPPROTO_IPV6, IPV6_2292PKTINFO),
#else
  M(IPPROTO_IPV6, IPV6_2292PKTINFO),
#endif
#ifdef IPV6_2292RTHDR
  V(IPPROTO_IPV6, IPV6_2292RTHDR),
#else
  M(IPPROTO_IPV6, IPV6_2292RTHDR),
#endif
#ifdef IPV6_DSTOPTS
  V(IPPROTO_IPV6, IPV6_DSTOPTS),
#else
  M(IPPROTO_IPV6, IPV6_DSTOPTS),
#endif
#ifdef IPV6_HOPLIMIT
  V(IPPROTO_IPV6, IPV6_HOPLIMIT),
#else
  M(IPPROTO_IPV6, IPV6_HOPLIMIT),
#endif
#ifdef IPV6_HOPOPTS
  V(IPPROTO_IPV6, IPV6_HOPOPTS),
#else
  M(IPPROTO_IPV6, IPV6_HOPOPTS),
#endif
#ifdef IPV6_HDRINCL
  V(IPPROTO_IPV6, IPV6_HDRINCL),
#else
  M(IPPROTO_IPV6, IPV6_HDRINCL),
#endif
#ifdef IPV6_NEXTHOP
  V(IPPROTO_IPV6, IPV6_NEXTHOP),
#else
  M(IPPROTO_IPV6, IPV6_NEXTHOP),
#endif
#ifdef IPV6_PATHMTU
  V(IPPROTO_IPV6, IPV6_PATHMTU),
#else
  M(IPPROTO_IPV6, IPV6_PATHMTU),
#endif
#ifdef IPV6_RTHDR
  V(IPPROTO_IPV6, IPV6_RTHDR),
#else
  M(IPPROTO_IPV6, IPV6_RTHDR),
#endif
#ifdef IPV6_RTHDRDSTOPTS
  V(IPPROTO_IPV6, IPV6_RTHDRDSTOPTS),
#else
  M(IPPROTO_IPV6, IPV6_RTHDRDSTOPTS),
#endif
#ifdef IPV6_RXDSTOPTS
  V(IPPROTO_IPV6, IPV6_RXDSTOPTS),
#else
  M(IPPROTO_IPV6, IPV6_RXDSTOPTS),
#endif
#ifdef IPV6_RXHOPOPTS
  V(IPPROTO_IPV6, IPV6_RXHOPOPTS),
#else
  M(IPPROTO_IPV6, IPV6_RXHOPOPTS),
#endif
#ifdef IPV6_ROUTER_ALERT_ISOLATE
  V(IPPROTO_IPV6, IPV6_ROUTER_ALERT_ISOLATE),
#else
  M(IPPROTO_IPV6, IPV6_ROUTER_ALERT_ISOLATE),
#endif
#ifdef IPV6_AUTHHDR
  V(IPPROTO_IPV6, IPV6_AUTHHDR),
#else
  M(IPPROTO_IPV6, IPV6_AUTHHDR),
#endif
#ifdef IPV6_IPSEC_POLICY
  V(IPPROTO_IPV6, IPV6_IPSEC_POLICY),
#else
  M(IPPROTO_IPV6, IPV6_IPSEC_POLICY),
#endif
#ifdef IPV6_XFRM_POLICY
  V(IPPROTO_IPV6, IPV6_XFRM_POLICY),
#else
  M(IPPROTO_IPV6, IPV6_XFRM_POLICY),
#endif
#ifdef TCP_REPAIR
  V(IPPROTO_TCP, TCP_REPAIR),
#else
  M(IPPROTO_TCP, TCP_REPAIR),
#endif
#ifdef TCP_REPAIR_QUEUE
  V(IPPROTO_TCP, TCP_REPAIR_QUEUE),
#else
  M(IPPROTO_TCP, TCP_REPAIR_QUEUE),
#endif
#ifdef TCP_QUEUE_SEQ
  V(IPPROTO_TCP, TCP_QUEUE_SEQ),
#else
  M(IPPROTO_TCP, TCP_QUEUE_SEQ),
#endif
#ifdef TCP_SAVED_SYN
  V(IPPROTO_TCP, TCP_SAVED_SYN),
#else
  M(IPPROTO_TCP, TCP_SAVED_SYN),
#endif
#ifdef TCP_ULP
  V(IPPROTO_TCP, TCP_ULP),
#else
  M(IPPROTO_TCP, TCP_ULP),
#endif
#ifdef TCP_FASTOPEN_KEY
  V(IPPROTO_TCP, TCP_FASTOPEN_KEY),
#else
  M(IPPROTO_TCP, TCP_FASTOPEN_KEY),
#endif
#ifdef TCP_CC_INFO
  V(IPPROTO_TCP, TCP_CC_INFO),
#else
  M(IPPROTO_TCP, TCP_CC_INFO),
#endif
#ifdef UDP_ENCAP
  V(IPPROTO_UDP, UDP_ENCAP),
#else
  M(IPPROTO_UDP, UDP_ENCAP),
#endif
};

static const char *why(int number) {
  switch (number) {
    case ENOPROTOOPT: return "ENOPROTOOPT"; case ENOTCONN: return "ENOTCONN"; case EADDRNOTAVAIL: return "EADDRNOTAVAIL";
    case ENODATA: return "ENODATA"; case EPROTONOSUPPORT: return "EPROTONOSUPPORT";
  }
  return errname(number);
}
static const char *result(int failed) { return failed ? why(errno) : "ok"; }

static void show(int fd, const struct row *r) {
  unsigned char buffer[256];
  socklen_t length = sizeof buffer;
  memset(buffer, 0, sizeof buffer);
  if (getsockopt(fd, r->level, r->name, buffer, &length) < 0) { printf(" get %s", why(errno)); return; }
  int value = 0;
  memcpy(&value, buffer, length < 4 ? length : 4);
  // The processor a packet last came in on.
  if (r->level == SOL_SOCKET && (r->text[3] == 'I')) value = value >= 0;
  printf(" get %d/%u", value, (unsigned)length);
}

int main(void) {
  static const struct { const char *text; int family, type; } kinds[] = {
    { "tcp", AF_INET, SOCK_STREAM }, { "udp", AF_INET, SOCK_DGRAM }, { "tcp6", AF_INET6, SOCK_STREAM }, { "udp6", AF_INET6, SOCK_DGRAM },
  };
  for (unsigned k = 0; k < sizeof kinds / sizeof *kinds; k++) {
    for (unsigned i = 0; i < sizeof rows / sizeof *rows; i++) {
      const struct row *r = &rows[i];
      int v6 = kinds[k].family == AF_INET6;
      if (r->level == IPPROTO_TCP && kinds[k].type != SOCK_STREAM) continue;
      if (r->level == IPPROTO_UDP && kinds[k].type != SOCK_DGRAM) continue;
      // IPv6 on its sockets, the rest on IPv4's.
      if ((r->level == IPPROTO_IPV6) != v6) continue;
      if (r->name < 0) { printf("%s %s: undefined\n", kinds[k].text, r->text); continue; }
      int fd = socket(kinds[k].family, kinds[k].type, 0);
      if (fd < 0) { printf("%s socket %s\n", kinds[k].text, why(errno)); return 1; }
      printf("%s %s:", kinds[k].text, r->text);
      show(fd, r);
      for (int on = 1; on >= 0; on--) {
        printf(" set%d %s", on, result(setsockopt(fd, r->level, r->name, &on, sizeof on) < 0));
        show(fd, r);
      }
      puts("");
      close(fd);
    }
  }
  return 0;
}
