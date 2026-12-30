// covers: f:getaddrinfo f:freeaddrinfo f:gai_strerror f:getnameinfo b:28 b:30
// Numeric and local names with every hint, errors by name, lengths for getnameinfo, and 32 threads at once.
#include <arpa/inet.h>
#include <errno.h>
#include <net/if.h>
#include <netdb.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

static const char *eai(int e) {
	switch (e) {
	case 0: return "0";
	case EAI_AGAIN: return "EAI_AGAIN";
	case EAI_BADFLAGS: return "EAI_BADFLAGS";
	case EAI_FAIL: return "EAI_FAIL";
	case EAI_FAMILY: return "EAI_FAMILY";
	case EAI_MEMORY: return "EAI_MEMORY";
	case EAI_NONAME: return "EAI_NONAME";
	case EAI_SERVICE: return "EAI_SERVICE";
	case EAI_SOCKTYPE: return "EAI_SOCKTYPE";
	case EAI_SYSTEM: return "EAI_SYSTEM";
	case EAI_OVERFLOW: return "EAI_OVERFLOW";
	}
	return e == EAI_NODATA ? "EAI_NODATA" : e == EAI_ADDRFAMILY ? "EAI_ADDRFAMILY" : "other";
}
static int order(const void *a, const void *b) { return strcmp(a, b); }
/* The list as sorted lines, raw sockets left out: not every C library adds one. */
static void list(struct addrinfo *r) {
	static char l[64][200];
	int n = 0;
	for (struct addrinfo *p = r; p && n < 64; p = p->ai_next) {
		char h[INET6_ADDRSTRLEN] = "?";
		int port = 0;
		unsigned scope = 0;
		if (p->ai_socktype == SOCK_RAW) continue;
		if (p->ai_family == AF_INET) {
			struct sockaddr_in *s = (void *)p->ai_addr;
			inet_ntop(AF_INET, &s->sin_addr, h, sizeof h);
			port = ntohs(s->sin_port);
		} else if (p->ai_family == AF_INET6) {
			struct sockaddr_in6 *s = (void *)p->ai_addr;
			inet_ntop(AF_INET6, &s->sin6_addr, h, sizeof h);
			port = ntohs(s->sin6_port);
			scope = s->sin6_scope_id;
		}
		snprintf(l[n++], 200, "%s %s:%d t%d p%d len %d fam %d scope %u", p->ai_family == AF_INET ? "4" : "6", h, port,
			p->ai_socktype, p->ai_protocol, (int)p->ai_addrlen, p->ai_addr->sa_family == p->ai_family, scope);
	}
	qsort(l, n, 200, order);
	for (int i = 0; i < n; i++) printf("   %s\n", l[i]);
}
static void ask(const char *node, const char *serv, int flags, int family, int type, int proto) {
	struct addrinfo h = {0}, *r = 0;
	h.ai_flags = flags; h.ai_family = family; h.ai_socktype = type; h.ai_protocol = proto;
	int e = getaddrinfo(node, serv, &h, &r);
	printf("gai %s %s f%x af%d t%d p%d: %s", node ? node : "NULL", serv ? serv : "NULL", flags, family == AF_INET ? 4 : family == AF_INET6 ? 6 : family == AF_UNSPEC ? 0 : 1, type, proto, eai(e));
	if (!e && (flags & AI_CANONNAME) && r->ai_canonname) printf(" canon %s", r->ai_canonname);
	puts("");
	if (!e) { list(r); freeaddrinfo(r); }
}
static void name(const char *ip, int port, unsigned scope, int flags, int hl, int sl) {
	struct sockaddr_storage ss;
	memset(&ss, 0, sizeof ss);
	socklen_t len;
	if (strchr(ip, ':')) {
		struct sockaddr_in6 *s = (void *)&ss;
		s->sin6_family = AF_INET6; s->sin6_port = htons(port); s->sin6_scope_id = scope;
		inet_pton(AF_INET6, ip, &s->sin6_addr);
		len = sizeof *s;
	} else {
		struct sockaddr_in *s = (void *)&ss;
		s->sin_family = AF_INET; s->sin_port = htons(port);
		inet_pton(AF_INET, ip, &s->sin_addr);
		len = sizeof *s;
	}
	char h[NI_MAXHOST] = "-", v[32] = "-";
	int e = getnameinfo((void *)&ss, len, hl < 0 ? 0 : h, hl < 0 ? 0 : hl, sl < 0 ? 0 : v, sl < 0 ? 0 : sl, flags);
	printf("gni %s %d sc%u f%x hl%d sl%d: %s", ip, port, scope, flags, hl, sl, eai(e));
	if (!e) printf(" %s %s", hl > 0 ? h : "-", sl > 0 ? v : "-");
	puts("");
}
static void *many(void *arg) {
	long i = (long)arg, bad = 0;
	for (int k = 0; k < 40; k++) {
		struct addrinfo h = {0}, *r;
		h.ai_socktype = SOCK_STREAM;
		char ip[32];
		snprintf(ip, sizeof ip, "10.%ld.%d.1", i, k);
		const char *n = k & 1 ? "localhost" : ip;
		h.ai_family = AF_INET;
		if (getaddrinfo(n, "80", &h, &r)) { bad++; continue; }
		char got[INET_ADDRSTRLEN];
		inet_ntop(AF_INET, &((struct sockaddr_in *)r->ai_addr)->sin_addr, got, sizeof got);
		bad += strcmp(got, k & 1 ? "127.0.0.1" : ip) != 0;
		freeaddrinfo(r);
		char host[64], serv[16];
		struct sockaddr_in s = {.sin_family = AF_INET, .sin_port = htons(80)};
		inet_pton(AF_INET, "127.0.0.1", &s.sin_addr);
		bad += getnameinfo((void *)&s, sizeof s, host, sizeof host, serv, sizeof serv, 0) != 0 || strcmp(serv, "http");
	}
	return (void *)bad;
}
int main(void) {
	const char *hosts[] = {"127.0.0.1", "::1", "0.0.0.0", "::", "1.2.3.4", "::ffff:1.2.3.4", "fe80::1%lo", "fe80::1%1", "ff02::1%lo", "127.1", "0x7f.1", "2130706433"};
	for (unsigned i = 0; i < sizeof hosts / sizeof *hosts; i++) ask(hosts[i], "80", AI_NUMERICHOST, AF_UNSPEC, SOCK_STREAM, 0);
	ask("1.2.3.4", "80", 0, AF_UNSPEC, 0, 0);
	ask("1.2.3.4", 0, 0, AF_UNSPEC, 0, 0);
	ask("1.2.3.4", "0", 0, AF_UNSPEC, SOCK_DGRAM, 0);
	ask("1.2.3.4", "65535", 0, AF_UNSPEC, SOCK_STREAM, 0);
	ask("1.2.3.4", "53", 0, AF_UNSPEC, 0, IPPROTO_UDP);
	ask("1.2.3.4", "53", 0, AF_UNSPEC, 0, IPPROTO_TCP);
	ask(0, "80", 0, AF_UNSPEC, SOCK_STREAM, 0);
	ask(0, "80", AI_PASSIVE, AF_UNSPEC, SOCK_STREAM, 0);
	ask(0, "80", AI_PASSIVE, AF_INET, SOCK_STREAM, 0);
	ask(0, "80", 0, AF_INET6, SOCK_STREAM, 0);
	ask(0, "http", AI_PASSIVE | AI_NUMERICHOST, AF_INET, SOCK_STREAM, 0);
	ask(0, 0, 0, AF_UNSPEC, 0, 0);
	ask("localhost", "80", 0, AF_INET, SOCK_STREAM, 0);
	ask("localhost", 0, AI_CANONNAME, AF_INET, SOCK_STREAM, 0);
	ask("127.0.0.1", 0, AI_CANONNAME, AF_INET, SOCK_STREAM, 0);
	ask("::1", 0, AI_CANONNAME, AF_UNSPEC, SOCK_STREAM, 0);
	ask("1.2.3.4", 0, AI_V4MAPPED, AF_INET6, SOCK_STREAM, 0);
	ask("1.2.3.4", 0, AI_V4MAPPED | AI_ALL, AF_INET6, SOCK_STREAM, 0);
	ask("localhost", "80", AI_NUMERICHOST, AF_UNSPEC, SOCK_STREAM, 0);
	ask("1.2.3.4", "http", AI_NUMERICSERV, AF_UNSPEC, SOCK_STREAM, 0);
	ask("1.2.3.4", "http", 0, AF_UNSPEC, SOCK_STREAM, 0);
	ask("1.2.3.4", "https", 0, AF_UNSPEC, 0, 0);
	ask("1.2.3.4", "domain", 0, AF_UNSPEC, 0, 0);
	ask("1.2.3.4", "smtp", 0, AF_UNSPEC, SOCK_STREAM, 0);
	ask("1.2.3.4", "tftp", 0, AF_UNSPEC, SOCK_DGRAM, 0);
	ask("1.2.3.4", "tftp", 0, AF_UNSPEC, SOCK_STREAM, 0);
	ask("1.2.3.4", "nosuchservice", 0, AF_UNSPEC, SOCK_STREAM, 0);
	ask("1.2.3.4", "-1", 0, AF_UNSPEC, SOCK_STREAM, 0);
	ask("1.2.3.4", "80x", 0, AF_UNSPEC, SOCK_STREAM, 0);
	ask("", "80", 0, AF_UNSPEC, SOCK_STREAM, 0);
	ask("1.2.3.4", "80", 0, AF_UNIX, SOCK_STREAM, 0);
	ask("1.2.3.4", "80", 0x10000, AF_UNSPEC, SOCK_STREAM, 0);
	ask("nothing.invalid", "80", 0, AF_UNSPEC, SOCK_STREAM, 0);
	ask("a..b", "80", 0, AF_UNSPEC, SOCK_STREAM, 0);
	{
		char big[300];
		memset(big, 'a', 299); big[299] = 0;
		struct addrinfo *r;
		printf("long name %s\n", eai(getaddrinfo(big, 0, 0, &r)));
		struct addrinfo *n = 0;
		int e = getaddrinfo("1.2.3.4", 0, 0, &n);
		printf("null hints %s family %d\n", eai(e), n ? n->ai_family == AF_INET : -1);
		if (!e) { list(n); freeaddrinfo(n); }
	}
	/* The texts differ between C libraries; each must be its own and not empty. */
	int codes[] = {EAI_AGAIN, EAI_BADFLAGS, EAI_FAIL, EAI_FAMILY, EAI_MEMORY, EAI_NONAME, EAI_SERVICE, EAI_SOCKTYPE, EAI_SYSTEM, EAI_OVERFLOW};
	int distinct = 1;
	for (int i = 0; i < 10; i++) {
		distinct &= gai_strerror(codes[i])[0] != 0 && strcmp(gai_strerror(codes[i]), gai_strerror(12345)) != 0;
		for (int k = 0; k < i; k++) distinct &= strcmp(gai_strerror(codes[i]), gai_strerror(codes[k])) != 0;
	}
	printf("strerror distinct %d unknown %d\n", distinct, gai_strerror(12345)[0] != 0);
	int nn = NI_NUMERICHOST | NI_NUMERICSERV;
	name("1.2.3.4", 80, 0, nn, 64, 32);
	name("::1", 80, 0, nn, 64, 32);
	name("::ffff:1.2.3.4", 1, 0, nn, 64, 32);
	name("fe80::1", 80, 1, nn, 64, 32);
	name("fe80::1", 80, 99, nn, 64, 32);
	name("ff02::1", 80, 1, nn, 64, 32);
	name("2001:db8::1", 80, 1, nn, 64, 32);
	name("127.0.0.1", 80, 0, 0, 64, 32);
	name("127.0.0.1", 80, 0, NI_NAMEREQD, 64, 32);
	name("127.0.0.1", 22, 0, NI_NUMERICHOST, 64, 32);
	name("127.0.0.1", 59999, 0, NI_NUMERICHOST, 64, 32);
	name("192.0.2.1", 80, 0, NI_NAMEREQD, 64, 32);
	name("192.0.2.1", 80, 0, 0, 64, 32);
	name("1.2.3.4", 80, 0, nn, 8, 32);
	name("1.2.3.4", 80, 0, nn, 7, 32);
	name("1.2.3.4", 80, 0, nn, 64, 3);
	name("1.2.3.4", 80, 0, nn, 64, 2);
	name("1.2.3.4", 80, 0, nn, -1, 32);
	name("1.2.3.4", 80, 0, nn, 64, -1);
	name("1.2.3.4", 80, 0, nn, -1, -1);
	name("1.2.3.4", 80, 0, nn, 0, 0);
	{
		char h[64];
		struct sockaddr_in s = {.sin_family = AF_INET};
		printf("gni short salen %s\n", eai(getnameinfo((void *)&s, 4, h, sizeof h, 0, 0, nn)));
	}
	pthread_t t[32];
	long bad = 0;
	for (long i = 0; i < 32; i++) pthread_create(&t[i], 0, many, (void *)i);
	for (int i = 0; i < 32; i++) { void *v; pthread_join(t[i], &v); bad += (long)v; }
	printf("32 threads bad %ld\n", bad);
	return 0;
}
