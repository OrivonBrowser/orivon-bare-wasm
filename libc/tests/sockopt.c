// The IP, IPv6 and TCP socket options: the host's ones are set and read back, keepalive timing is kept, the tuning ones
// are taken, and the rest are refused.
#include <errno.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <unistd.h>
#include "check.h"

static int set(int fd, int level, int name, int value) { return setsockopt(fd, level, name, &value, sizeof(value)); }
static int get(int fd, int level, int name) {
	int value = -12345;
	socklen_t length = sizeof(value);
	return getsockopt(fd, level, name, &value, &length) == 0 ? value : -errno;
}

int main(void)
{
	int udp = socket(AF_INET, SOCK_DGRAM, 0), tcp = socket(AF_INET, SOCK_STREAM, 0), six = socket(AF_INET6, SOCK_DGRAM, 0);
	CHECK(udp >= 0 && tcp >= 0 && six >= 0, "sockets");
	CHECK(set(udp, IPPROTO_IP, IP_TTL, 5) == 0 && get(udp, IPPROTO_IP, IP_TTL) == 5, "IP_TTL set and read back");
	CHECK(set(udp, IPPROTO_IP, IP_TTL, -1) == 0 && get(udp, IPPROTO_IP, IP_TTL) == 64, "IP_TTL -1 is the default");
	CHECK(set(udp, IPPROTO_IP, IP_TTL, 0) == -1 && errno == EINVAL, "IP_TTL 0 is refused");
	CHECK(set(udp, IPPROTO_IP, IP_TTL, 256) == -1 && errno == EINVAL, "IP_TTL 256 is refused");
	CHECK(set(six, IPPROTO_IPV6, IPV6_UNICAST_HOPS, 9) == 0 && get(six, IPPROTO_IPV6, IPV6_UNICAST_HOPS) == 9, "IPV6_UNICAST_HOPS");
	CHECK(set(udp, IPPROTO_IP, IP_MULTICAST_TTL, 3) == 0 && get(udp, IPPROTO_IP, IP_MULTICAST_TTL) == 3, "IP_MULTICAST_TTL");
	unsigned char one = 1;
	CHECK(setsockopt(udp, IPPROTO_IP, IP_MULTICAST_LOOP, &one, 1) == 0 && get(udp, IPPROTO_IP, IP_MULTICAST_LOOP) == 1, "IP_MULTICAST_LOOP, one byte");
	CHECK(set(udp, IPPROTO_IP, IP_MULTICAST_LOOP, 0) == 0 && get(udp, IPPROTO_IP, IP_MULTICAST_LOOP) == 0, "IP_MULTICAST_LOOP off");
	CHECK(set(six, IPPROTO_IPV6, IPV6_MULTICAST_LOOP, 1) == 0 && get(six, IPPROTO_IPV6, IPV6_MULTICAST_LOOP) == 1, "IPV6_MULTICAST_LOOP");
	CHECK(get(tcp, IPPROTO_TCP, TCP_KEEPIDLE) == 7200 && get(tcp, IPPROTO_TCP, TCP_KEEPCNT) == 9, "keepalive defaults");
	CHECK(set(tcp, IPPROTO_TCP, TCP_KEEPIDLE, 30) == 0 && set(tcp, IPPROTO_TCP, TCP_KEEPINTVL, 5) == 0 && set(tcp, IPPROTO_TCP, TCP_KEEPCNT, 4) == 0, "keepalive set");
	CHECK(get(tcp, IPPROTO_TCP, TCP_KEEPIDLE) == 30 && get(tcp, IPPROTO_TCP, TCP_KEEPINTVL) == 5 && get(tcp, IPPROTO_TCP, TCP_KEEPCNT) == 4, "keepalive read back");
	close(tcp);
	tcp = socket(AF_INET, SOCK_STREAM, 0);
	CHECK(get(tcp, IPPROTO_TCP, TCP_KEEPIDLE) == 7200, "a new socket has the defaults again");
	CHECK(set(tcp, IPPROTO_TCP, TCP_CORK, 1) == 0 && set(tcp, IPPROTO_TCP, TCP_QUICKACK, 1) == 0 && set(tcp, IPPROTO_TCP, TCP_NOTSENT_LOWAT, 1) == 0, "tuning options taken");
	CHECK(setsockopt(tcp, IPPROTO_TCP, TCP_CONGESTION, "bbr", 3) == 0, "TCP_CONGESTION taken");
	CHECK(set(tcp, SOL_SOCKET, SO_PRIORITY, 1) == 0 && set(tcp, SOL_SOCKET, SO_BUSY_POLL, 1) == 0 && get(tcp, SOL_SOCKET, SO_KEEPALIVE) == 0, "SO_PRIORITY and SO_BUSY_POLL are taken and set nothing else");
	CHECK(set(udp, IPPROTO_IP, 10 /* IP_MTU_DISCOVER */, 2) == 0 && get(udp, IPPROTO_IP, 10) == 2, "don't fragment is kept and read back");
	CHECK(set(udp, IPPROTO_IPV6, 62 /* IPV6_DONTFRAG */, 1) == -1 && errno == ENOPROTOOPT, "an IPv4 socket has no IPv6 options");
	CHECK(set(1, IPPROTO_IP, IP_TTL, 5) == -1 && errno == ENOTSOCK, "not a socket");
	DONE();
}
