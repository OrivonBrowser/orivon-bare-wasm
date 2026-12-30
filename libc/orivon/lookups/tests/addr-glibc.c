// Where glibc answers hints and ports its own way: which error, a numeric address of the other family, a port only a services
// file names.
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
int main(void) {
	ask("1.2.3.4", "53", 0, AF_UNSPEC, SOCK_STREAM, IPPROTO_UDP);
	ask("1.2.3.4", 0, 0, AF_INET6, SOCK_STREAM, 0);
	ask("::1", 0, 0, AF_INET, SOCK_STREAM, 0);
	ask("::ffff:1.2.3.4", 0, 0, AF_INET, SOCK_STREAM, 0);
	ask("1.2.3.4", "", 0, AF_UNSPEC, SOCK_STREAM, 0);
	ask("1.2.3.4", "80", 0, AF_UNSPEC, 77, 0);
	ask(0, "80", AI_CANONNAME, AF_UNSPEC, SOCK_STREAM, 0);
	name("127.0.0.1", 512, 0, NI_NUMERICHOST, 64, 32);
	name("127.0.0.1", 512, 0, NI_NUMERICHOST | NI_DGRAM, 64, 32);
	name("127.0.0.1", 514, 0, NI_NUMERICHOST, 64, 32);
	name("127.0.0.1", 514, 0, NI_NUMERICHOST | NI_DGRAM, 64, 32);
	return 0;
}
