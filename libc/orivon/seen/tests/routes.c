// What a route socket lists, under both of its names: lo and eth0, their addresses, and a default route on eth0 that names
// no gateway.
// covers: o:AF_NETLINK o:AF_ROUTE
// linux: no, a computer's own cards and gateway differ
#include <arpa/inet.h>
#include <linux/netlink.h>
#include <linux/rtnetlink.h>
#include <net/if.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static char names[8][IF_NAMESIZE + 1];
static int indexes[8], links, defaults;

static const struct rtattr *attribute(const struct nlmsghdr *h, size_t fixed, int type) {
	const struct rtattr *a = (const struct rtattr *)((const char *)NLMSG_DATA(h) + NLMSG_ALIGN(fixed));
	int left = h->nlmsg_len - NLMSG_LENGTH(NLMSG_ALIGN(fixed));
	for (; RTA_OK(a, left); a = RTA_NEXT(a, left))
		if (a->rta_type == type) return a;
	return NULL;
}

static const char *named(int index) {
	for (int i = 0; i < links; i++)
		if (indexes[i] == index) return names[i];
	return "?";
}

static void one(const struct nlmsghdr *h) {
	char text[INET6_ADDRSTRLEN] = "?";
	if (h->nlmsg_type == RTM_NEWLINK) {
		const struct ifinfomsg *m = NLMSG_DATA(h);
		const struct rtattr *a = attribute(h, sizeof *m, IFLA_IFNAME);
		if (a && links < 8) { snprintf(names[links], sizeof names[0], "%s", (const char *)RTA_DATA(a)); indexes[links++] = m->ifi_index; }
		printf("link %s up %d loopback %d\n", a ? (const char *)RTA_DATA(a) : "?", !!(m->ifi_flags & IFF_UP), !!(m->ifi_flags & IFF_LOOPBACK));
	} else if (h->nlmsg_type == RTM_NEWADDR) {
		const struct ifaddrmsg *m = NLMSG_DATA(h);
		const struct rtattr *a = attribute(h, sizeof *m, IFA_ADDRESS);
		if (m->ifa_family != AF_INET) return; /* IPv6 addresses depend on the computer */
		if (a) inet_ntop(m->ifa_family, RTA_DATA(a), text, sizeof text);
		if (!strcmp(named(m->ifa_index), "lo") && m->ifa_family == AF_INET) printf("address of lo %s/%d\n", text, m->ifa_prefixlen);
		else printf("address of %s, ipv4\n", named(m->ifa_index));
	} else if (h->nlmsg_type == RTM_NEWROUTE) {
		const struct rtmsg *m = NLMSG_DATA(h);
		if (m->rtm_family != AF_INET || m->rtm_dst_len) return;
		const struct rtattr *out = attribute(h, sizeof *m, RTA_OIF);
		int index = out ? *(const int *)RTA_DATA(out) : 0;
		defaults++;
		printf("default route on %s, gateway %s\n", named(index), attribute(h, sizeof *m, RTA_GATEWAY) ? "named" : "none named");
	}
}

static void dump(int fd, int type) {
	struct { struct nlmsghdr h; struct rtgenmsg g; } ask = { { .nlmsg_len = NLMSG_LENGTH(sizeof(struct rtgenmsg)), .nlmsg_type = type,
		.nlmsg_flags = NLM_F_REQUEST | NLM_F_DUMP, .nlmsg_seq = type }, { .rtgen_family = AF_UNSPEC } };
	if (send(fd, &ask, ask.h.nlmsg_len, 0) != (int)ask.h.nlmsg_len) { perror("send"); exit(1); }
	static _Alignas(8) char answer[32768];
	for (;;) {
		int n = recv(fd, answer, sizeof answer, 0);
		if (n <= 0) { perror("recv"); exit(1); }
		for (struct nlmsghdr *h = (void *)answer; NLMSG_OK(h, n); h = NLMSG_NEXT(h, n)) {
			if (h->nlmsg_type == NLMSG_DONE) return;
			if (h->nlmsg_type == NLMSG_ERROR) { puts("refused"); exit(1); }
			one(h);
		}
	}
}

int main(void) {
	static const struct { int family; const char *name; } ways[] = { { AF_ROUTE, "AF_ROUTE" }, { AF_NETLINK, "AF_NETLINK" } };
	printf("one family %d\n", AF_ROUTE == AF_NETLINK);
	for (int i = 0; i < 2; i++) {
		int fd = socket(ways[i].family, SOCK_RAW, NETLINK_ROUTE);
		if (fd < 0) { perror(ways[i].name); return 1; }
		struct sockaddr_nl me = { .nl_family = AF_NETLINK };
		printf("%s: bind %d\n", ways[i].name, bind(fd, (void *)&me, sizeof me));
		links = defaults = 0;
		dump(fd, RTM_GETLINK);
		dump(fd, RTM_GETADDR);
		dump(fd, RTM_GETROUTE);
		printf("default routes %d\n", defaults);
		close(fd);
	}
	return 0;
}
