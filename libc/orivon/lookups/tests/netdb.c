// covers: f:getprotobyname f:getprotobynumber f:getprotoent f:setprotoent f:endprotoent f:getservbyname f:getservbyname_r f:getservbyport f:getservbyport_r f:getservent f:setservent f:endservent f:getnetbyname f:getnetbyaddr f:getnetent f:setnetent f:endnetent b:29
// Protocols and services as every Linux names them, their _r forms with buffers too short, and walking the lists.
#include <arpa/inet.h>
#include <errno.h>
#include <netdb.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>

static void proto(const char *what, struct protoent *p) {
	printf("%s: %s %d\n", what, p ? p->p_name : "NULL", p ? p->p_proto : -1);
}
static void serv(const char *what, struct servent *s) {
	printf("%s: %s %d %s\n", what, s ? s->s_name : "NULL", s ? ntohs(s->s_port) : -1, s ? s->s_proto : "-");
}
static void *many(void *arg) {
	long bad = 0;
	for (int i = 0; i < 100; i++) {
		struct servent s, *r = 0;
		char b[1024];
		int e = getservbyname_r(i & 1 ? "smtp" : "ssh", "tcp", &s, b, sizeof b, &r);
		bad += e || !r || ntohs(r->s_port) != (i & 1 ? 25 : 22);
		e = getservbyport_r(htons(i & 1 ? 80 : 443), "tcp", &s, b, sizeof b, &r);
		bad += e || !r || strcmp(r->s_name, i & 1 ? "http" : "https");
	}
	return (void *)bad;
}
int main(void) {
	const char *protos[] = {"ip", "icmp", "igmp", "tcp", "udp", "ipv6", "ipv6-icmp", "gre", "esp", "ah", "sctp", "nosuch", ""};
	for (int i = 0; i < 13; i++) proto(protos[i], getprotobyname(protos[i]));
	int numbers[] = {0, 1, 2, 6, 17, 41, 47, 50, 51, 58, 132, 250, -1, 100000};
	for (int i = 0; i < 14; i++) {
		char w[32];
		sprintf(w, "number %d", numbers[i]);
		proto(w, getprotobynumber(numbers[i]));
	}
	setprotoent(0);
	static const char *other[] = {"TCP", "UDP", "ICMP", "IPv6", "IPv6-ICMP", "SCTP", "UDPLite", "IP", "Tcp"};
	for (int i = 0; i < 9; i++) {
		struct protoent *q = getprotobyname(other[i]);
		printf("other name %s: %d %s %s\n", other[i], q ? q->p_proto : -1, q ? q->p_name : "-", q && q->p_aliases[0] ? q->p_aliases[0] : "-");
	}
	struct protoent *p = getprotoent();
	char first[64] = "";
	if (p) strcpy(first, p->p_name);
	printf("first protocol %s %d\n", first, p ? p->p_proto : -1);
	int n = 0, tcp = 0, udp = 0;
	for (; p && n < 1000; p = getprotoent(), n++) { tcp |= !strcmp(p->p_name, "tcp") && p->p_proto == 6; udp |= !strcmp(p->p_name, "udp") && p->p_proto == 17; }
	printf("protocols end %d many %d tcp %d udp %d again null %d\n", n < 1000, n > 5, tcp, udp, !getprotoent());
	setprotoent(1);
	p = getprotoent();
	printf("rewound %d\n", p && !strcmp(p->p_name, first));
	endprotoent();
	p = getprotoent();
	printf("after end %d\n", p && !strcmp(p->p_name, first));

	const char *names[] = {"ftp", "ssh", "telnet", "smtp", "domain", "http", "pop3", "imap2", "https", "ntp", "snmp", "ldap", "tftp", "submission", "imaps", "nosuch", "HTTP", "80", ""};
	for (int i = 0; i < 19; i++) {
		char w[64];
		sprintf(w, "%s/tcp", names[i]); serv(w, getservbyname(names[i], "tcp"));
		sprintf(w, "%s/udp", names[i]); serv(w, getservbyname(names[i], "udp"));
	}
	serv("domain/any", getservbyname("domain", 0));
	serv("http/bad proto", getservbyname("http", "nosuch"));
	int ports[] = {0, 1, 21, 22, 25, 53, 80, 110, 123, 143, 443, 512, 513, 514, 993, 65000};
	for (int i = 0; i < 16; i++) {
		char w[64];
		sprintf(w, "port %d/tcp", ports[i]); serv(w, getservbyport(htons(ports[i]), "tcp"));
		sprintf(w, "port %d/udp", ports[i]); serv(w, getservbyport(htons(ports[i]), "udp"));
	}
	serv("port 80/any", getservbyport(htons(80), 0));
	/* How much of a middling buffer suffices is each library's own: only none and plenty. */
	for (int size = 0; size <= 2048; size = size ? size * 4 : 128) {
		struct servent s, *r = (void *)1;
		char b[2048];
		int e = getservbyname_r("http", "tcp", &s, b, size, &r);
		printf("byname_r %d: %s %d\n", size, e == ERANGE ? "ERANGE" : e ? strerror(e) : "0", r == &s ? ntohs(s.s_port) : r ? -2 : -1);
		r = (void *)1;
		e = getservbyport_r(htons(80), "tcp", &s, b, size, &r);
		printf("byport_r %d: %s %s\n", size, e == ERANGE ? "ERANGE" : e ? strerror(e) : "0", r == &s ? s.s_name : r ? "stray" : "NULL");
	}
	{
		struct servent s, *r = (void *)1;
		char b[1024];
		int e = getservbyname_r("nosuch", "tcp", &s, b, sizeof b, &r);
		printf("byname_r nosuch %d %d\n", e == 0 || e == ENOENT, !r);
	}
	setservent(0);
	struct servent *s = getservent();
	first[0] = 0;
	if (s) strcpy(first, s->s_name);
	int http = 0;
	for (n = 0; s && n < 100000; s = getservent(), n++) http |= !strcmp(s->s_name, "http") && ntohs(s->s_port) == 80 && !strcmp(s->s_proto, "tcp");
	printf("services end %d many %d http %d again null %d\n", n < 100000, n > 30, http, !getservent());
	setservent(1);
	s = getservent();
	printf("rewound %d\n", s && !strcmp(s->s_name, first));
	/* a lookup in between must not lose the place */
	s = getservent();
	char second[64] = "";
	if (s) strcpy(second, s->s_name);
	setservent(0);
	getservent();
	getservbyname("ssh", "tcp");
	s = getservent();
	printf("lookup keeps place %d\n", s && !strcmp(s->s_name, second));
	endservent();
	s = getservent();
	printf("after end %d\n", s && !strcmp(s->s_name, first));
	endservent();

	printf("net nosuch %d %d\n", !getnetbyname("nosuchnet"), !getnetbyaddr(0x123456, AF_INET));
	printf("net bad type %d\n", !getnetbyaddr(127, AF_UNIX));
	setnetent(0);
	for (n = 0; getnetent() && n < 1000; n++);
	printf("nets end %d\n", n < 1000);
	setnetent(1);
	endnetent();

	pthread_t t[16];
	long bad = 0;
	for (int i = 0; i < 16; i++) pthread_create(&t[i], 0, many, 0);
	for (int i = 0; i < 16; i++) { void *v; pthread_join(t[i], &v); bad += (long)v; }
	printf("16 threads bad %ld\n", bad);
	return 0;
}
