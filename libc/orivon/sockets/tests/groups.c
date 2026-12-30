// Multicast and broadcast inside one program family: what a join and a drop answer, and who hears what.
// build: fork
// covers: f:bind f:fork
#include <arpa/inet.h>
#include <errno.h>
#include <net/if.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#define GROUP "239.7.7.7"

static const char *name(int e)
{
	switch (e) {
	case 0: return "ok";
	case EADDRINUSE: return "EADDRINUSE";
	case EADDRNOTAVAIL: return "EADDRNOTAVAIL";
	case EINVAL: return "EINVAL";
	case ENODEV: return "ENODEV";
	case EPROTO: return "EPROTO";
	case ENOPROTOOPT: return "ENOPROTOOPT";
	case EACCES: return "EACCES";
	case ENOBUFS: return "ENOBUFS";
	default: return strerror(e);
	}
}

static int set(int fd, int level, int option, const void *value, socklen_t length)
{
	return setsockopt(fd, level, option, value, length) ? errno : 0;
}

static int join(int fd, int option, const char *group, const char *on)
{
	struct ip_mreq m = { .imr_multiaddr.s_addr = inet_addr(group), .imr_interface.s_addr = inet_addr(on) };
	return set(fd, IPPROTO_IP, option, &m, sizeof m);
}

static int source(int fd, int option, const char *group, const char *from)
{
	struct ip_mreq_source m = { .imr_multiaddr.s_addr = inet_addr(group), .imr_interface.s_addr = inet_addr("127.0.0.1"),
		.imr_sourceaddr.s_addr = inet_addr(from) };
	return set(fd, IPPROTO_IP, option, &m, sizeof m);
}

static int receiver(int port)
{
	int fd = socket(AF_INET, SOCK_DGRAM, 0), one = 1;
	setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
	struct sockaddr_in at = { .sin_family = AF_INET, .sin_port = htons(port) };
	if (bind(fd, (void *)&at, sizeof at)) printf("bind: %s\n", name(errno));
	return fd;
}

static void heard(const char *label, int fd)
{
	struct pollfd p = { .fd = fd, .events = POLLIN };
	char got[64] = "";
	int count = 0;
	while (poll(&p, 1, 200) > 0) {
		ssize_t n = recv(fd, got, sizeof got - 1, 0);
		if (n < 0) break;
		got[n] = 0;
		count++;
	}
	printf("%s hears %d %s\n", label, count, count ? got : "-");
}

static void to(int fd, const char *address, int port, const char *text)
{
	struct sockaddr_in at = { .sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = inet_addr(address) };
	ssize_t n = sendto(fd, text, strlen(text), 0, (void *)&at, sizeof at);
	printf("send %s: %s\n", text, n < 0 ? name(errno) : "ok");
}

int main(void)
{
	int port = 47311, a = receiver(port), b = receiver(port), sender = socket(AF_INET, SOCK_DGRAM, 0);
	struct in_addr lo = { inet_addr("127.0.0.1") };
	printf("sender card %s\n", name(set(sender, IPPROTO_IP, IP_MULTICAST_IF, &lo, sizeof lo)));

	printf("join %s\n", name(join(a, IP_ADD_MEMBERSHIP, GROUP, "127.0.0.1")));
	printf("join again %s\n", name(join(a, IP_ADD_MEMBERSHIP, GROUP, "127.0.0.1")));
	printf("join not a group %s\n", name(join(a, IP_ADD_MEMBERSHIP, "10.0.0.1", "127.0.0.1")));
	printf("join unknown card %s\n", name(join(a, IP_ADD_MEMBERSHIP, "239.7.7.8", "10.255.254.253")));
	printf("short %s\n", name(set(a, IPPROTO_IP, IP_ADD_MEMBERSHIP, "abcd", 4)));
	printf("drop not joined %s\n", name(join(b, IP_DROP_MEMBERSHIP, GROUP, "127.0.0.1")));
	to(sender, GROUP, port, "one");
	heard("a", a);
	heard("b, not joined", b);
	printf("join b %s\n", name(join(b, IP_ADD_MEMBERSHIP, GROUP, "127.0.0.1")));
	to(sender, GROUP, port, "two");
	heard("a", a);
	heard("b", b);
	unsigned char off = 0, on = 1;
	printf("loop off %s\n", name(set(sender, IPPROTO_IP, IP_MULTICAST_LOOP, &off, 1)));
	to(sender, GROUP, port, "three");
	heard("a", a);
	set(sender, IPPROTO_IP, IP_MULTICAST_LOOP, &on, 1);
	printf("drop a %s\n", name(join(a, IP_DROP_MEMBERSHIP, GROUP, "127.0.0.1")));
	printf("drop a again %s\n", name(join(a, IP_DROP_MEMBERSHIP, GROUP, "127.0.0.1")));
	int all = 0;
	set(a, IPPROTO_IP, IP_MULTICAST_ALL, &all, sizeof all);
	to(sender, GROUP, port, "four");
	heard("a, dropped", a);
	heard("b", b);
	join(b, IP_DROP_MEMBERSHIP, GROUP, "127.0.0.1");

	printf("source join %s\n", name(source(a, IP_ADD_SOURCE_MEMBERSHIP, GROUP, "10.9.9.9")));
	printf("source join again %s\n", name(source(a, IP_ADD_SOURCE_MEMBERSHIP, GROUP, "10.9.9.9")));
	to(sender, GROUP, port, "five");
	heard("a, another source", a);
	printf("source add %s\n", name(source(a, IP_ADD_SOURCE_MEMBERSHIP, GROUP, "127.0.0.1")));
	to(sender, GROUP, port, "six");
	heard("a, its source", a);
	printf("source drop unknown %s\n", name(source(a, IP_DROP_SOURCE_MEMBERSHIP, GROUP, "10.8.8.8")));
	printf("source drop %s\n", name(source(a, IP_DROP_SOURCE_MEMBERSHIP, GROUP, "127.0.0.1")));
	printf("source drop last %s\n", name(source(a, IP_DROP_SOURCE_MEMBERSHIP, GROUP, "10.9.9.9")));
	printf("drop after %s\n", name(join(a, IP_DROP_MEMBERSHIP, GROUP, "127.0.0.1")));
	printf("join any source %s\n", name(join(a, IP_ADD_MEMBERSHIP, GROUP, "127.0.0.1")));
	printf("then source join %s\n", name(source(a, IP_ADD_SOURCE_MEMBERSHIP, GROUP, "127.0.0.1")));
	printf("block %s\n", name(source(a, IP_BLOCK_SOURCE, GROUP, "127.0.0.1")));
	to(sender, GROUP, port, "seven");
	heard("a, blocked", a);
	printf("unblock %s\n", name(source(a, IP_UNBLOCK_SOURCE, GROUP, "127.0.0.1")));
	printf("unblock again %s\n", name(source(a, IP_UNBLOCK_SOURCE, GROUP, "127.0.0.1")));
	to(sender, GROUP, port, "eight");
	heard("a, unblocked", a);
	join(a, IP_DROP_MEMBERSHIP, GROUP, "127.0.0.1");

	struct group_req req = { .gr_interface = if_nametoindex("lo") };
	struct sockaddr_in g = { .sin_family = AF_INET, .sin_addr.s_addr = inet_addr(GROUP) };
	memcpy(&req.gr_group, &g, sizeof g);
	printf("MCAST_JOIN_GROUP %s\n", name(set(a, IPPROTO_IP, MCAST_JOIN_GROUP, &req, sizeof req)));
	to(sender, GROUP, port, "nine");
	heard("a", a);
	printf("MCAST_LEAVE_GROUP %s\n", name(set(a, IPPROTO_IP, MCAST_LEAVE_GROUP, &req, sizeof req)));

	int stream = socket(AF_INET, SOCK_STREAM, 0);
	printf("join on a stream %s\n", name(join(stream, IP_ADD_MEMBERSHIP, GROUP, "127.0.0.1")));
	int limit = 0, e = 0;
	for (; limit < 40; limit++) {
		char group[32];
		snprintf(group, sizeof group, "239.9.0.%d", limit + 1);
		if ((e = join(b, IP_ADD_MEMBERSHIP, group, "127.0.0.1"))) break;
	}
	printf("memberships %d then %s\n", limit, name(e));
	close(b);

	int child_socket = receiver(port + 1);
	join(child_socket, IP_ADD_MEMBERSHIP, GROUP, "127.0.0.1");
	fflush(stdout);
	if (!fork()) {
		heard("child", child_socket);
		return 0;
	}
	to(sender, GROUP, port + 1, "ten");
	wait(0);

	int caster = socket(AF_INET, SOCK_DGRAM, 0), one = 1;
	int c = receiver(port + 2), d = receiver(port + 2);
	to(caster, "127.255.255.255", port + 2, "shout");
	printf("SO_BROADCAST %s\n", name(set(caster, SOL_SOCKET, SO_BROADCAST, &one, sizeof one)));
	to(caster, "127.255.255.255", port + 2, "shout");
	heard("c", c);
	heard("d", d);
	return 0;
}
