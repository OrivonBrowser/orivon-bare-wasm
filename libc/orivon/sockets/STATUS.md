# Sockets: what a program sees

| name | state | what a program sees |
|---|---|---|
| Unix sockets by path (stream, datagram) | full | `bind` makes a socket file every program of the family finds; errors as Linux. |
| Unix abstract names, autobind | full | Work between all programs of the family. |
| `SOCK_SEQPACKET`, `socketpair` | full | Message boundaries, `MSG_TRUNC`, `EPIPE` as Linux. |
| Socket file left by an earlier run | full | Is a socket to `stat`; `connect` answers `ECONNREFUSED`, `bind` `EADDRINUSE`, as with a stale socket on Linux. |
| Unix socket path and the app's `net` | full | A program's listener and the app's `net` reach each other by path; descriptors cannot cross that way (`EOPNOTSUPP`). |
| Unix sockets between two `spawn` calls, or with Node `net` | different | Each started program has its own names; the Node side cannot listen on a path at all. |
| `cmsghdr`, `CMSG_*`, `msg_control` | full | As Linux, for 32-bit words. |
| `SCM_RIGHTS`, `MSG_CMSG_CLOEXEC`, `MSG_CTRUNC` | full | Any open file passes between processes; files nobody receives are closed. |
| `SCM_CREDENTIALS`, `SO_PASSCRED`, `SO_PEERCRED` | full | The sender's process, user and group; claiming another's is `EPERM`. |
| `IP_PKTINFO`, `IPV6_RECVPKTINFO`, `IP_RECVORIGDSTADDR` | different | From outside, a socket bound to any address is told this computer's first address. |
| `IP_RECVTTL`, `IPV6_RECVHOPLIMIT`, `IP_RECVTOS`, `IPV6_RECVTCLASS` | different | Told for datagrams of the family; the network gives the host none, so those carry no item. |
| `SO_TIMESTAMP`, `SO_TIMESTAMPNS` | full | Time of arrival, on datagram sockets. |
| `SO_TIMESTAMPING` | different | Kept and read back; no timestamps are added. |
| `sendmmsg`, `recvmmsg`, `MSG_WAITFORONE`, timeout | full | As Linux; a burst sent in one call goes out whole, up to what the site may have under way. |
| `SO_TIMESTAMP`, `SO_TIMESTAMPNS`, `SO_TIMESTAMPING` | different | Kept and read back; no message carries a time. Said once on the console. |
| `MSG_PEEK`, `MSG_TRUNC`, `MSG_WAITALL`, `MSG_DONTWAIT`, `MSG_NOSIGNAL`, `MSG_MORE` | full | As Linux; `MSG_ERRQUEUE` finds it empty (`EAGAIN`). |
| `MSG_OOB`, `sockatmark` | needs orivon | No urgent data: `send` is `EOPNOTSUPP`, `recv` `EINVAL`, the mark is never reached. |
| `SO_RCVBUF`, `SO_SNDBUF`, `SO_RCVLOWAT`, `SO_PEEK_OFF`, `SO_LINGER`, `SO_*TIMEO` | full | Act, and read back as Linux does. |
| `SO_DOMAIN`, `SO_PROTOCOL`, `SO_TYPE`, `SO_COOKIE`, `SO_ERROR`, `SO_ACCEPTCONN`, `SO_MEMINFO` | full | Answer for the socket. |
| `UDP_SEGMENT`, `UDP_CORK` | full | One send is cut into datagrams; corked sends leave as one. |
| `TCP_INFO` | different | State and round trip from `connect` are true; retransmits and losses read 0. |
| `TCP_DEFER_ACCEPT`, `TCP_USER_TIMEOUT`, `TCP_LINGER2`, `TCP_MAXSEG`, `TCP_WINDOW_CLAMP` | different | Kept and read back as Linux; the computer's own TCP timing stands. |
| `TCP_CORK`, `TCP_QUICKACK`, `TCP_NOTSENT_LOWAT`, `TCP_CONGESTION`, `TCP_FASTOPEN*`, `SO_PRIORITY`, `SO_BUSY_POLL`, `UDP_GRO` | full | Kept and read back; they only tune speed. |
| `TCP_KEEPIDLE`, `TCP_KEEPINTVL`, `TCP_KEEPCNT` | needs orivon | Kept and read back; keepalive can only be switched on or off. |
| `IP_TOS`, `IPV6_TCLASS`, `IP_MTU_DISCOVER`, `IPV6_DONTFRAG`, `IP_MINTTL` | needs orivon | Kept and read back; packets leave with the computer's own settings. |
| `IP_ADD_MEMBERSHIP`, `IP_DROP_MEMBERSHIP`, `MCAST_JOIN_GROUP` and source forms, `sock_join_multicast_v4` | different | Full in the family by `lo`; outside needs udp.discovery, else `ENODEV` and a console line. Leaves by the default card. |
| `IPV6_JOIN_GROUP`, `IPV6_LEAVE_GROUP`, `sock_join_multicast_v6` | different | Full in the family by `lo`; outside needs udp.discovery and a socket that speaks IPv6, else `ENODEV`. |
| `IP_MULTICAST_TTL`, `IPV6_MULTICAST_HOPS`, `IP_MULTICAST_LOOP` | different | The hop limit reaches the wire where the browser applies it; other programs of the computer hear whatever `LOOP` says. |
| `IP_MULTICAST_IF`, `IPV6_MULTICAST_IF` | different | Kept, checked and used for the family; the computer's usual card sends outside. |
| `SO_BROADCAST`, sends to 255.255.255.255 and to a network's address | different | `EACCES` without the option; outside needs udp.discovery; a network is taken to be 24 bits wide. |
| `SO_REUSEPORT`, `SO_REUSEADDR` on a shared UDP port | different | Groups and broadcasts reach every socket; other datagrams reach one, chosen by connection. |
| `SO_BINDTODEVICE`, `SO_BINDTOIFINDEX`, `IP_UNICAST_IF` | needs orivon | The card choice is kept and read back only. |
| `SO_MARK`, `SO_DEBUG`, `IP_TRANSPARENT`, `TCP_REPAIR`, `SO_*BUFFORCE` | full | Refused as to an ordinary Linux user. |
| `SO_ATTACH_FILTER`, `IP_HDRINCL`, `TCP_ULP` | full | As a kernel without it, or without raw sockets. |
| `AF_NETLINK` route dumps | different | Links `lo` and `eth0`, their addresses, local routes and a default route on `eth0` for each version it has; no hardware address, no gateway. |
| `NETLINK_KOBJECT_UEVENT` | full | Binds and stays silent. |
| Other address families, `SOCK_RAW` | full | `EAFNOSUPPORT` and `EPERM`; every `AF_` name is in the header. |
| `getifaddrs`, `if_nametoindex`, `if_nameindex` | different | Cards are `lo` and `eth0`; an outside address has no netmask wider than itself. |
| `ioctl` `SIOCGIF*`, `SIOCGIFCONF`, `SIOCOUTQ`, `SIOCINQ` | different | Same two cards; hardware address reads zero; changing a card is `EPERM`. |
| `SIOCGIFBR` | full | As a kernel without bridges (`ENOPKG`). |
| `socketpair` with a bad pointer | different | NULL is `EFAULT`; another bad address is written to, as WebAssembly has no unmapped memory. |
| `syscall()` with a socket number | full | Reaches the same calls. |
| `SHUT_RD`, `SHUT_WR`, `SHUT_RDWR`, `SOCK_NONBLOCK`, `SOCK_CLOEXEC` as numbers | full | 0, 1, 2 and Linux's flag bits. |
| `shutdown(SHUT_RD)` on a Unix socket | full | What had already arrived is still read, then end of file. |
| `bind` to one of the computer's own addresses | limit | Reached there only where the browser takes `address`; else a listener answers on every address, said once for each port. |
| `connect` after `bind` to a port | limit | The peer sees that port where the browser takes `localPort`; else one the computer chose. |
| `SO_LINGER` zero, unread data at `close`, a killed process | limit | A reset where the browser has `TcpSocket.reset`; else an aborted stream. |
| `net/if_arp.h`, `net/ethernet.h`, `net/route.h`, `netinet/if_ether.h`, `netpacket/packet.h`, `linux/netlink.h`, `linux/rtnetlink.h` | full | Installed. |
| Restart without downtime (`SO_REUSEPORT`, TCP and UDP) | full | The port stays reachable from outside while any socket holds it; accepted connections outlive their listener. |

## NEEDS ORIVON

| Member | What it would give | Today |
|---|---|---|
| `TcpSocket.setKeepAlive(on, { idleMs, intervalMs, count })` | keepalive times | only on or off |
| `net.connect({ host, port, localPort })`, `listen` and `udpBind` with `address`, `TcpSocket.reset()` | `bind` before `connect`, one address, a reset | used where present; else the computer picks, every address answers |
| `Datagram.tos`, `Datagram.dontFragment`, and `ttl` and `tos` on arrivals | QUIC and probing programs | not sent, not told |
| `udp.discovery` grant, `UdpSocket.joinGroup(group, { address? })`, `leaveGroup`, `udpBind({ reuseAddress })` | multicast | used where present, else `ENODEV` |
| `net.resolve({ hostname, type })` | MX, TXT, SRV and every other record, through the kernel's name server | no name server; no such records |
| `net.localAddresses()` with prefix, card name, hardware address, gateway | true cards and routes | two made-up names, no netmask outside loopback, hardware addresses of zeros; a card broadcasts to its 24-bit network |
| `TcpSocket.sendUrgent` and urgent data on arrival | `MSG_OOB` | refused |
| `connect` again after a refused one | full | The error once, then ECONNABORTED where it was read, then a new attempt. |
| `accept` and other socket calls on `O_PATH` | full | EBADF. |
| a server that may not listen outside | different | `listen` succeeds, only the program's own family reaches it, and one console line says so. |

## To join with other lanes

- `meta`: `credentialsOf` (`kernel/sockets/ancillary.ts`) reads `process.credentials`, and answers user 1000 until that is there.
- `ioctl`: `OpenFile.ioctl` and number 29 are in; another area's requests add a method on its file.
| `IPV6_V6ONLY` | full | As on Linux: `0.0.0.0` and `[::]` may both listen on one port when the IPv6 socket is IPv6 only. |
| `MSG_MORE` and `TCP_CORK` on a stream | full | Held bytes leave with what ends them, when the cork comes out, at close, or after 200 ms. |
