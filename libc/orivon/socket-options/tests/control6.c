// control.c on IPv6: what recvmsg tells beside a datagram of this computer. Apart: it needs a computer with IPv6.
// limit: 200
// covers: o:IPV6_RECVPKTINFO o:IPV6_RECVHOPLIMIT o:IPV6_RECVTCLASS o:IPV6_ORIGDSTADDR o:IPV6_RECVORIGDSTADDR o:IPV6_TCLASS o:IPV6_UNICAST_HOPS
#define FAMILY 1
#include "control.c"
