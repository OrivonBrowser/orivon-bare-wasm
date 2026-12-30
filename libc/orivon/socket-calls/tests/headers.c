// covers: h:arpa/ftp.h h:arpa/inet.h h:arpa/nameser_compat.h h:arpa/nameser.h h:arpa/telnet.h h:arpa/tftp.h h:net/if.h h:netinet/icmp6.h h:netinet/igmp.h h:netinet/in.h h:netinet/in_systm.h h:netinet/ip6.h h:netinet/ip.h h:netinet/ip_icmp.h h:netinet/tcp.h h:netinet/udp.h h:netpacket/packet.h h:net/ethernet.h h:net/if_arp.h h:netinet/ether.h h:netinet/if_ether.h h:net/route.h
#include <sys/types.h>
#include <sys/socket.h>
#include <arpa/ftp.h>
#include <arpa/inet.h>
#include <arpa/nameser_compat.h>
#include <arpa/nameser.h>
#define TELCMDS
#define TELOPTS
#include <arpa/telnet.h>
#include <arpa/tftp.h>
#include <net/if.h>
#include <netinet/icmp6.h>
#include <netinet/igmp.h>
#include <netinet/in.h>
#include <netinet/in_systm.h>
#include <netinet/ip6.h>
#include <netinet/ip.h>
#include <netinet/ip_icmp.h>
#include <netinet/tcp.h>
#include <netinet/udp.h>
#include <netpacket/packet.h>
#include <net/ethernet.h>
#include <net/if_arp.h>
#include <netinet/ether.h>
#include <netinet/if_ether.h>
#include <net/route.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#define S(t) printf("sizeof " #t " %zu\n", sizeof(t))
#define O(t, m) printf("offset " #t "." #m " %zu\n", offsetof(t, m))
#define V(x) printf(#x " %ld\n", (long)(x))

int main(void) {
  S(struct sockaddr_in); S(struct sockaddr_in6); S(struct sockaddr_ll); S(struct sockaddr_storage); S(struct in_addr); S(struct in6_addr); S(struct ip_mreq); S(struct ip_mreqn); S(struct ipv6_mreq);
  S(struct in_pktinfo); S(struct in6_pktinfo);
  O(struct sockaddr_in, sin_port); O(struct sockaddr_in, sin_addr); O(struct sockaddr_in6, sin6_flowinfo); O(struct sockaddr_in6, sin6_addr); O(struct sockaddr_in6, sin6_scope_id); O(struct sockaddr_ll, sll_addr);
  S(struct iphdr); S(struct ip); O(struct iphdr, saddr); O(struct iphdr, protocol); O(struct ip, ip_src); O(struct ip, ip_p); S(struct ip_timestamp);
  S(struct ip6_hdr); O(struct ip6_hdr, ip6_src); S(struct ip6_frag); S(struct ip6_ext); S(struct ip6_opt);
  S(struct tcphdr); O(struct tcphdr, th_seq); O(struct tcphdr, th_sum); S(struct udphdr); O(struct udphdr, uh_ulen); O(struct udphdr, check);
  S(struct icmphdr); S(struct icmp6_hdr); S(struct icmp6_filter); S(struct nd_router_advert); S(struct igmp); S(struct ether_header); S(struct ether_addr); S(struct arphdr); S(struct ether_arp); S(struct arpreq);
  
  { struct ip h; memset(&h, 0, sizeof h); h.ip_v = 4; h.ip_hl = 5; printf("version nibble %02x\n", *(unsigned char *)&h); }
  { struct tcphdr h; memset(&h, 0, sizeof h); h.th_off = 5; h.th_flags = TH_SYN | TH_ACK; unsigned char *p = (void *)&h; printf("tcp bytes %02x %02x\n", p[12], p[13]); h.syn = 0; h.fin = 1; printf("tcp bytes %02x\n", p[13]); }
  V(IPPROTO_IP); V(IPPROTO_ICMP); V(IPPROTO_IGMP); V(IPPROTO_TCP); V(IPPROTO_UDP); V(IPPROTO_IPV6); V(IPPROTO_ICMPV6); V(IPPROTO_RAW); V(IPPROTO_SCTP);
  V(IP_TOS); V(IP_TTL); V(IP_HDRINCL); V(IP_PKTINFO); V(IP_RECVTTL); V(IP_MULTICAST_IF); V(IP_MULTICAST_TTL); V(IP_ADD_MEMBERSHIP); V(IP_MTU_DISCOVER); V(IP_PMTUDISC_DO);
  V(IPV6_V6ONLY); V(IPV6_JOIN_GROUP); V(IPV6_UNICAST_HOPS); V(IPV6_RECVPKTINFO); V(IPV6_TCLASS);
  V(TCP_NODELAY); V(TCP_MAXSEG); V(TCP_CORK); V(TCP_KEEPIDLE); V(TCP_KEEPINTVL); V(TCP_KEEPCNT); V(TCP_INFO); V(TCP_QUICKACK); V(TCP_CONGESTION); V(TCP_USER_TIMEOUT); V(TCP_FASTOPEN);
  V(INADDR_ANY); V(INADDR_LOOPBACK); printf("INADDR_BROADCAST %08x INADDR_NONE %08x\n", (unsigned)INADDR_BROADCAST, (unsigned)INADDR_NONE); V(INET_ADDRSTRLEN); V(INET6_ADDRSTRLEN); V(IFNAMSIZ);
  V(ETH_ALEN); V(ETHERTYPE_IP); V(ETHERTYPE_ARP); V(ETH_P_IP); V(ARPHRD_ETHER); V(ARPOP_REQUEST); V(ICMP_ECHO); V(ICMP_ECHOREPLY); V(ICMP_DEST_UNREACH); V(ICMP6_ECHO_REQUEST); V(IGMP_MEMBERSHIP_QUERY);
  V(IFF_UP); V(IFF_LOOPBACK); V(IFF_BROADCAST); V(IFF_MULTICAST); V(RTF_UP); V(RTF_GATEWAY);
  V(SEGSIZE); V(RRQ); V(DATA); V(ACK); V(ERROR); V(IAC); V(DONT); V(TELOPT_ECHO); V(MODE_S); V(PRELIM); V(COMPLETE); V(TYPE_A);
  V(NS_PACKETSZ); V(NS_MAXDNAME); V(ns_t_a); V(ns_t_aaaa); V(ns_c_in); V(T_A); V(T_MX); V(C_IN); V(QUERY); V(NOERROR); V(NXDOMAIN); V(HFIXEDSZ); S(HEADER);
  printf("telnet %s %s\n", TELCMD(IAC), TELOPT(TELOPT_ECHO));
  unsigned char buf[8] = {0x12, 0x34, 0x56, 0x78};
  unsigned char *p = buf; unsigned v16; unsigned long v32;
  NS_GET16(v16, p); p = buf; NS_GET32(v32, p); printf("get %04x %08lx\n", v16, v32);
  p = buf; NS_PUT16(0xabcd, p); printf("put %02x %02x %d\n", buf[0], buf[1], (int)(p - buf));
  struct icmp6_filter f; ICMP6_FILTER_SETBLOCKALL(&f); ICMP6_FILTER_SETPASS(ICMP6_ECHO_REQUEST, &f); printf("filter %d %d\n", !!ICMP6_FILTER_WILLPASS(ICMP6_ECHO_REQUEST, &f), !!ICMP6_FILTER_WILLBLOCK(1, &f));
  struct in6_addr a6 = IN6ADDR_LOOPBACK_INIT; printf("in6 %d %d %d\n", !!IN6_IS_ADDR_LOOPBACK(&a6), !!IN6_IS_ADDR_UNSPECIFIED(&in6addr_any), !!IN6_IS_ADDR_V4MAPPED(&a6));
  struct in_addr a4; printf("aton %d %d %d\n", inet_aton("10.0x1.1", &a4), inet_pton(AF_INET, "10.1.1", &a4), inet_addr("1.2.3.256") == INADDR_NONE);
  printf("classful %d %08x %s\n", !!IN_CLASSA(0x0a000001), inet_network("10.1"), inet_ntoa(inet_makeaddr(10, 1)));
  char text[64]; inet_pton(AF_INET6, "2001:DB8::0:1", &a6); printf("ntop %s\n", inet_ntop(AF_INET6, &a6, text, sizeof text));
  inet_pton(AF_INET6, "::ffff:1.2.3.4", &a6); printf("ntop %s short %s\n", inet_ntop(AF_INET6, &a6, text, sizeof text), inet_ntop(AF_INET6, &a6, text, 4) ? "ok" : "null");
  struct ether_addr *e = ether_aton("0:1a:2B:3c:4:ff"); printf("ether %s\n", e ? ether_ntoa(e) : "none");
  char host[64]; struct ether_addr h2; printf("ether_line %d %s\n", ether_line("01:02:03:04:05:06 box", &h2, host), host);
  printf("if_nameindex %d\n", if_nameindex() != 0);
  return 0;
}
