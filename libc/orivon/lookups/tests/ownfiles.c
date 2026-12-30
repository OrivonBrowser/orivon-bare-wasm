// covers: f:gethostbyname f:sethostent f:gethostent f:endhostent f:getnetent f:getnetbyname f:getnetbyaddr f:setnetent f:endnetent f:getservbyname f:getservent f:ether_hostton f:ether_ntohost f:getaddrinfo f:getnameinfo
// A site's /etc/hosts, /etc/services, /etc/networks and /etc/ethers are what the lookups read.
// linux: no, it reads files of /etc that the site ships
// host: --dir site-names
#include <arpa/inet.h>
#include <errno.h>
#include <netdb.h>
#include <netinet/ether.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static void he(const char *what, struct hostent *h) {
	if (!h) { printf("%s: none\n", what); return; }
	char b[INET6_ADDRSTRLEN];
	printf("%s: %s type %d len %d", what, h->h_name, h->h_addrtype == AF_INET ? 4 : 6, h->h_length);
	for (char **a = h->h_addr_list; *a; a++) printf(" %s", inet_ntop(h->h_addrtype, *a, b, sizeof b));
	for (char **a = h->h_aliases; *a; a++) printf(" alias %s", *a);
	puts("");
}
static void gai(const char *name, int family) {
	struct addrinfo h = {0}, *r = 0;
	h.ai_family = family; h.ai_socktype = SOCK_STREAM; h.ai_flags = AI_CANONNAME;
	int e = getaddrinfo(name, "myserv", &h, &r);
	printf("gai %s:", name);
	if (e) { printf(" error %d\n", e == EAI_NONAME); return; }
	printf(" canon %s", r->ai_canonname);
	for (struct addrinfo *p = r; p; p = p->ai_next) {
		char b[INET6_ADDRSTRLEN];
		void *a = p->ai_family == AF_INET ? (void *)&((struct sockaddr_in *)p->ai_addr)->sin_addr : (void *)&((struct sockaddr_in6 *)p->ai_addr)->sin6_addr;
		printf(" %s:%d", inet_ntop(p->ai_family, a, b, sizeof b), ntohs(((struct sockaddr_in *)p->ai_addr)->sin_port));
	}
	puts("");
	freeaddrinfo(r);
}
int main(void) {
	he("alpha", gethostbyname("alpha"));
	he("alpha.example", gethostbyname("alpha.example"));
	he("ALPHA", gethostbyname("ALPHA"));
	he("beta", gethostbyname("beta"));
	he("gamma6", gethostbyname2("gamma", AF_INET6));
	he("gamma4", gethostbyname("gamma"));
	he("delta", gethostbyname("delta"));
	gai("alpha", AF_INET);
	gai("alpha", AF_UNSPEC);
	gai("gamma", AF_UNSPEC);
	gai("a1", AF_INET);
	gai("beta", AF_INET6);
	struct in_addr a;
	inet_pton(AF_INET, "10.1.2.3", &a);
	he("by addr", gethostbyaddr(&a, 4, AF_INET));
	struct sockaddr_in s = {.sin_family = AF_INET, .sin_port = htons(4242), .sin_addr = a};
	char h[64], v[32];
	int e = getnameinfo((void *)&s, sizeof s, h, sizeof h, v, sizeof v, NI_NAMEREQD);
	printf("gni %d %s %s\n", e, e ? "-" : h, e ? "-" : v);
	sethostent(0);
	struct hostent *x;
	for (int n = 0; n < 20 && (x = gethostent()); n++) he("hostent", x);
	sethostent(1);
	he("rewound", gethostent());
	endhostent();
	he("after end", gethostent());
	endhostent();
	struct servent *v1;
	setservent(0);
	for (int n = 0; n < 10 && (v1 = getservent()); n++) printf("servent %s %d %s %s\n", v1->s_name, ntohs(v1->s_port), v1->s_proto, v1->s_aliases[0] ? v1->s_aliases[0] : "-");
	endservent();
	v1 = getservbyname("other", "tcp");
	printf("alias %s %d\n", v1 ? v1->s_name : "none", v1 ? ntohs(v1->s_port) : -1);
	struct netent *ne;
	setnetent(0);
	for (int n = 0; n < 10 && (ne = getnetent()); n++) printf("netent %s %08x %d %s\n", ne->n_name, ne->n_net, ne->n_addrtype == AF_INET, ne->n_aliases[0] ? ne->n_aliases[0] : "-");
	setnetent(0);
	ne = getnetent();
	printf("net rewound %s\n", ne ? ne->n_name : "none");
	getnetent();
	endnetent();
	ne = getnetent();
	printf("net after end %s\n", ne ? ne->n_name : "none");
	endnetent();
	ne = getnetbyname("mynet");
	printf("netbyname %08x\n", ne ? ne->n_net : 0);
	ne = getnetbyname("alias2");
	printf("netbyalias %s\n", ne ? ne->n_name : "none");
	ne = getnetbyaddr(0x0a09, AF_INET);
	printf("netbyaddr %s\n", ne ? ne->n_name : "none");
	setnetent(0);
	getnetent();
	getnetbyname("loopback");
	getnetbyaddr(127, AF_INET);
	ne = getnetent();
	printf("net walk after a lookup %s\n", ne ? ne->n_name : "none");
	endnetent();
	struct ether_addr ea;
	char en[256] = "";
	e = ether_hostton("beta", &ea);
	printf("hostton %d %s\n", e, e ? "-" : ether_ntoa(&ea));
	struct ether_addr q = {{0, 0x11, 0x22, 0x33, 0x44, 0x55}};
	e = ether_ntohost(en, &q);
	printf("ntohost %d %s\n", e, e ? "-" : en);
	return 0;
}
