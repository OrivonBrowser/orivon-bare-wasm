// Each option of one level on each kind of socket, held to Linux's answers (probe.h).
// ROUTER_ALERT reads 0 as from Linux 6.18; 6.8 answers ENOPROTOOPT to reading it.
// limit: 200
// covers: o:IP_TOS o:IP_TTL o:IP_HDRINCL o:IP_OPTIONS o:IP_ROUTER_ALERT o:IP_RECVOPTS o:IP_RETOPTS o:IP_PKTINFO o:IP_MTU_DISCOVER
// covers: o:IP_RECVERR o:IP_RECVTTL o:IP_RECVTOS o:IP_FREEBIND o:IP_PASSSEC o:IP_TRANSPARENT o:IP_ORIGDSTADDR o:IP_MINTTL o:IP_NODEFRAG
// covers: o:IP_CHECKSUM o:IP_BIND_ADDRESS_NO_PORT o:IP_RECVFRAGSIZE o:IP_RECVERR_RFC4884 o:IP_MULTICAST_IF o:IP_MULTICAST_TTL
// covers: o:IP_MULTICAST_LOOP o:IP_MULTICAST_ALL o:IP_UNICAST_IF o:IP_RECVRETOPTS o:IP_RECVORIGDSTADDR
#include "probe.h"
#ifndef IP_TOS
#define IP_TOS 1
#endif
#ifndef IP_TTL
#define IP_TTL 2
#endif
#ifndef IP_HDRINCL
#define IP_HDRINCL 3
#endif
#ifndef IP_OPTIONS
#define IP_OPTIONS 4
#endif
#ifndef IP_ROUTER_ALERT
#define IP_ROUTER_ALERT 5
#endif
#ifndef IP_RECVOPTS
#define IP_RECVOPTS 6
#endif
#ifndef IP_RETOPTS
#define IP_RETOPTS 7
#endif
#ifndef IP_PKTINFO
#define IP_PKTINFO 8
#endif
#ifndef IP_MTU_DISCOVER
#define IP_MTU_DISCOVER 10
#endif
#ifndef IP_RECVERR
#define IP_RECVERR 11
#endif
#ifndef IP_RECVTTL
#define IP_RECVTTL 12
#endif
#ifndef IP_RECVTOS
#define IP_RECVTOS 13
#endif
#ifndef IP_FREEBIND
#define IP_FREEBIND 15
#endif
#ifndef IP_PASSSEC
#define IP_PASSSEC 18
#endif
#ifndef IP_TRANSPARENT
#define IP_TRANSPARENT 19
#endif
#ifndef IP_ORIGDSTADDR
#define IP_ORIGDSTADDR 20
#endif
#ifndef IP_MINTTL
#define IP_MINTTL 21
#endif
#ifndef IP_NODEFRAG
#define IP_NODEFRAG 22
#endif
#ifndef IP_CHECKSUM
#define IP_CHECKSUM 23
#endif
#ifndef IP_BIND_ADDRESS_NO_PORT
#define IP_BIND_ADDRESS_NO_PORT 24
#endif
#ifndef IP_RECVFRAGSIZE
#define IP_RECVFRAGSIZE 25
#endif
#ifndef IP_RECVERR_RFC4884
#define IP_RECVERR_RFC4884 26
#endif
#ifndef IP_MULTICAST_IF
#define IP_MULTICAST_IF 32
#endif
#ifndef IP_MULTICAST_TTL
#define IP_MULTICAST_TTL 33
#endif
#ifndef IP_MULTICAST_LOOP
#define IP_MULTICAST_LOOP 34
#endif
#ifndef IP_MULTICAST_ALL
#define IP_MULTICAST_ALL 49
#endif
#ifndef IP_UNICAST_IF
#define IP_UNICAST_IF 50
#endif
#ifndef IP_RECVRETOPTS
#define IP_RECVRETOPTS 7
#endif
#ifndef IP_RECVORIGDSTADDR
#define IP_RECVORIGDSTADDR 20
#endif
static const struct { const char *n; int o; } T[] = {
  {"IP_TOS", IP_TOS},
  {"IP_TTL", IP_TTL},
  {"IP_HDRINCL", IP_HDRINCL},
  {"IP_OPTIONS", IP_OPTIONS},
  {"IP_ROUTER_ALERT", IP_ROUTER_ALERT},
  {"IP_RECVOPTS", IP_RECVOPTS},
  {"IP_RETOPTS", IP_RETOPTS},
  {"IP_PKTINFO", IP_PKTINFO},
  {"IP_MTU_DISCOVER", IP_MTU_DISCOVER},
  {"IP_RECVERR", IP_RECVERR},
  {"IP_RECVTTL", IP_RECVTTL},
  {"IP_RECVTOS", IP_RECVTOS},
  {"IP_FREEBIND", IP_FREEBIND},
  {"IP_PASSSEC", IP_PASSSEC},
  {"IP_TRANSPARENT", IP_TRANSPARENT},
  {"IP_ORIGDSTADDR", IP_ORIGDSTADDR},
  {"IP_MINTTL", IP_MINTTL},
  {"IP_NODEFRAG", IP_NODEFRAG},
  {"IP_CHECKSUM", IP_CHECKSUM},
  {"IP_BIND_ADDRESS_NO_PORT", IP_BIND_ADDRESS_NO_PORT},
  {"IP_RECVFRAGSIZE", IP_RECVFRAGSIZE},
  {"IP_RECVERR_RFC4884", IP_RECVERR_RFC4884},
  {"IP_MULTICAST_IF", IP_MULTICAST_IF},
  {"IP_MULTICAST_TTL", IP_MULTICAST_TTL},
  {"IP_MULTICAST_LOOP", IP_MULTICAST_LOOP},
  {"IP_MULTICAST_ALL", IP_MULTICAST_ALL},
  {"IP_UNICAST_IF", IP_UNICAST_IF},
  {"IP_RECVRETOPTS", IP_RECVRETOPTS},
  {"IP_RECVORIGDSTADDR", IP_RECVORIGDSTADDR},
};
int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  for (unsigned i = 0; i < sizeof T / sizeof *T; i++) {
    probe(T[i].n, IPPROTO_IP, T[i].o, U4, 0);
    probe(T[i].n, IPPROTO_IP, T[i].o, T4, 0);
    probe(T[i].n, IPPROTO_IP, T[i].o, U6, 0);
    probe(T[i].n, IPPROTO_IP, T[i].o, UX, 0);
  }
  return 0;
}
