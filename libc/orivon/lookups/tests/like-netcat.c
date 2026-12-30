// covers: f:getaddrinfo f:freeaddrinfo f:getnameinfo f:getservbyname f:getservbyport f:gai_strerror
// What netcat does with a host and a port: ports by name or number, the lookups with its hints, a bind to a source address,
// a connection over TCP and a datagram over UDP to this computer, and the line that names the service.
#include <arpa/inet.h>
#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/select.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static int port_of(const char *s, const char *proto) {
	char *end; long n = strtol(s, &end, 10);
	if (*s && !*end && n >= 1 && n <= 65535) return n;
	struct servent *e = getservbyname(s, proto);
	return e ? ntohs(e->s_port) : -1;
}
static int dial(const char *host, const char *port, int udp, int numeric, const char *src) {
	struct addrinfo h = {0}, *res, *r;
	h.ai_socktype = udp ? SOCK_DGRAM : SOCK_STREAM;
	h.ai_protocol = udp ? IPPROTO_UDP : IPPROTO_TCP;
	if (numeric) h.ai_flags |= AI_NUMERICHOST;
	int e = getaddrinfo(host, port, &h, &res);
	if (e) { printf("getaddrinfo %s: %s\n", host, e == EAI_NONAME ? "EAI_NONAME" : "other"); return -1; }
	int s = -1;
	for (r = res; r; r = r->ai_next) {
		char ip[NI_MAXHOST];
		if (r->ai_family != AF_INET) continue;
		if ((s = socket(r->ai_family, r->ai_socktype | SOCK_NONBLOCK, r->ai_protocol)) < 0) continue;
		if (src) {
			struct addrinfo a = h, *ar;
			a.ai_family = r->ai_family; a.ai_flags = AI_PASSIVE;
			if (getaddrinfo(src, 0, &a, &ar)) { printf("source failed\n"); return -1; }
			printf("bind %d\n", bind(s, ar->ai_addr, ar->ai_addrlen));
			freeaddrinfo(ar);
		}
		if (getnameinfo(r->ai_addr, r->ai_addrlen, ip, sizeof ip, 0, 0, NI_NUMERICHOST)) printf("getnameinfo failed\n");
		else printf("address %s\n", ip);
		int c = connect(s, r->ai_addr, r->ai_addrlen);
		if (c < 0 && errno == EINPROGRESS) {
			fd_set w; FD_ZERO(&w); FD_SET(s, &w);
			struct timeval tv = {5, 0};
			int err = -1; socklen_t n = sizeof err;
			if (select(s + 1, 0, &w, 0, &tv) == 1) getsockopt(s, SOL_SOCKET, SO_ERROR, &err, &n);
			c = err ? -1 : 0;
		}
		if (c == 0) break;
		printf("connect failed\n");
		close(s); s = -1;
	}
	freeaddrinfo(res);
	return s;
}
static void report(const char *host, const char *port, const char *proto) {
	struct servent *sv = getservbyport(htons(atoi(port)), proto);
	printf("Connection to %s %s port [%s/%s] succeeded!\n", host, atoi(port) < 1024 ? port : "N", proto, sv ? sv->s_name : "*");
}
int main(void) {
	static const char *names[] = {"ssh", "http", "https", "smtp", "domain", "whois", "ftp", "telnet", "pop3", "imaps", "ldap", "nope-service", "0", "65536", "80x", ""};
	for (int i = 0; i < 16; i++) printf("port '%s' tcp %d udp %d\n", names[i], port_of(names[i], "tcp"), port_of(names[i], "udp"));
	for (int p = 20; p < 30; p++) {
		struct servent *s = getservbyport(htons(p), "tcp");
		printf("%d %s\n", p, s ? s->s_name : "*");
	}
	report("127.0.0.1", "22", "tcp");
	report("127.0.0.1", "80", "tcp");
	report("127.0.0.1", "53", "udp");

	int l = socket(AF_INET, SOCK_STREAM, 0), u = socket(AF_INET, SOCK_DGRAM, 0);
	struct sockaddr_in a = {.sin_family = AF_INET}, ua = a;
	a.sin_addr.s_addr = ua.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	socklen_t n = sizeof a, un = sizeof ua;
	if (bind(l, (void *)&a, n) || listen(l, 4) || getsockname(l, (void *)&a, &n)) { perror("listen"); return 1; }
	if (bind(u, (void *)&ua, un) || getsockname(u, (void *)&ua, &un)) { perror("udp"); return 1; }
	char tp[16], up[16];
	snprintf(tp, sizeof tp, "%d", ntohs(a.sin_port));
	snprintf(up, sizeof up, "%d", ntohs(ua.sin_port));
	const char *hosts[] = {"127.0.0.1", "localhost", "localhost"};
	for (int i = 0; i < 3; i++) {
		int s = dial(hosts[i], tp, 0, i == 0, i == 2 ? "127.0.0.1" : 0);
		if (s < 0) continue;
		int c = accept(l, 0, 0);
		char b[8] = {0};
		ssize_t w = write(s, "hi\n", 3), r = recv(c, b, 3, MSG_WAITALL);
		printf("sent %zd got %zd %s\n", w, r, b);
		report(hosts[i], tp, "tcp");
		close(s); close(c);
	}
	int s = dial("127.0.0.1", up, 1, 1, 0);
	if (s >= 0) {
		char b[8] = {0};
		ssize_t w = write(s, "X", 1), r = recv(u, b, 4, 0);
		printf("udp sent %zd got %zd %s\n", w, r, b);
	}
	dial("localhost", tp, 0, 1, 0);
	printf("closed port %d\n", dial("127.0.0.1", "1", 0, 1, 0));
	return 0;
}
