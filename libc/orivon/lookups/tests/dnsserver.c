// covers: f:res_query f:res_search f:res_querydomain f:res_send f:res_mkquery f:dn_expand f:ns_initparse f:ns_parserr
// The resolver calls against a name server of the program's own on 127.0.0.1: records of several kinds, the search list, a name
// that is not there, a failing server, an answer too long for a datagram, and no answer at all.
// linux: no, a name server binds port 53, which only a privileged program may
// host: --dir site-dns
// flags: -pthread
// limit: 120
#include <arpa/inet.h>
#include <arpa/nameser.h>
#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <pthread.h>
#include <resolv.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static int udp, tcp;

/* The answer to one query, by the first label of the name asked. Returns its length, 0 for silence. */
static int answer(const unsigned char *q, int n, unsigned char *a, int datagram) {
	char name[256];
	int used = dn_expand(q, q + n, q + 12, name, sizeof name);
	if (used < 0) return 0;
	int type = q[12 + used + 1], end = 12 + used + 4, count = 0, code = 0;
	memcpy(a, q, end);
	a[2] = 0x81; a[3] = 0x80;
	unsigned char *p = a + end;
	if (!strcmp(name, "silent.test")) return 0;
	if (!strcmp(name, "fail.test")) code = 2;
	else if (!strcmp(name, "refused.test")) code = 5;
	else if (!strcmp(name, "empty.test")) code = 0;
	else if (!strcmp(name, "big.test") && datagram) a[2] |= 2;
	else if (!strcmp(name, "mail.test") || !strcmp(name, "big.test") || !strcmp(name, "host.lab.test")) {
		int records = !strcmp(name, "big.test") ? 60 : 2;
		for (int i = 0; i < records; i++, count++) {
			unsigned char data[64];
			int len;
			if (type == ns_t_mx) {
				data[0] = 0; data[1] = 10 + i % 90;
				len = 2 + dn_comp(i % 2 ? "mx2.mail.test" : "mx1.mail.test", data + 2, 60, 0, 0);
			} else {
				len = snprintf((char *)data + 1, 60, "text record number %02d", i);
				data[0] = len++;
			}
			ns_put16(0xc00c, p); ns_put16(type, p + 2); ns_put16(1, p + 4); ns_put32(300 + i, p + 6); ns_put16(len, p + 10);
			memcpy(p + 12, data, len);
			p += 12 + len;
		}
	} else code = 3;
	a[3] |= code;
	ns_put16(1, a + 4); ns_put16(count, a + 6); ns_put16(0, a + 8); ns_put16(0, a + 10);
	return p - a;
}
static void *over_udp(void *x) {
	unsigned char q[512], a[4096];
	for (;;) {
		struct sockaddr_in from; socklen_t fl = sizeof from;
		int n = recvfrom(udp, q, sizeof q, 0, (void *)&from, &fl);
		if (n < 17) return x;
		int len = answer(q, n, a, 1);
		if (len) sendto(udp, a, len, 0, (void *)&from, fl);
	}
}
static void *over_tcp(void *x) {
	unsigned char q[512], a[4096], h[2];
	for (;;) {
		int c = accept(tcp, 0, 0);
		if (c < 0) return x;
		if (recv(c, h, 2, MSG_WAITALL) == 2) {
			int n = h[0] << 8 | h[1];
			if (n <= (int)sizeof q && recv(c, q, n, MSG_WAITALL) == n) {
				int len = answer(q, n, a, 0);
				ns_put16(len, h);
				send(c, h, 2, 0); send(c, a, len, 0);
			}
		}
		close(c);
	}
}
static void show(const char *what, const unsigned char *a, int got) {
	if (got < 0) { printf("%s: -1 h_errno %d\n", what, h_errno); return; }
	ns_msg m;
	if (ns_initparse(a, got, &m)) { printf("%s: %d bytes, not parsed\n", what, got); return; }
	int count = ns_msg_count(m, ns_s_an);
	printf("%s: code %d answers %d", what, ns_msg_getflag(m, ns_f_rcode), count);
	for (int i = 0; i < count; i += count > 4 ? count - 1 : 1) {
		ns_rr rr;
		if (ns_parserr(&m, ns_s_an, i, &rr)) { printf(" [bad]"); break; }
		printf(" [%s %d ttl %u", ns_rr_name(rr), ns_rr_type(rr), ns_rr_ttl(rr));
		if (ns_rr_type(rr) == ns_t_mx) {
			char x[256];
			dn_expand(ns_msg_base(m), ns_msg_end(m), ns_rr_rdata(rr) + 2, x, sizeof x);
			printf(" %u %s]", ns_get16(ns_rr_rdata(rr)), x);
		} else printf(" %.*s]", ns_rr_rdata(rr)[0], ns_rr_rdata(rr) + 1);
	}
	puts("");
}
int main(void) {
	setvbuf(stdout, 0, _IONBF, 0);
	struct sockaddr_in at = {.sin_family = AF_INET, .sin_port = htons(53), .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
	udp = socket(AF_INET, SOCK_DGRAM, 0);
	tcp = socket(AF_INET, SOCK_STREAM, 0);
	if (bind(udp, (void *)&at, sizeof at) || bind(tcp, (void *)&at, sizeof at) || listen(tcp, 4)) { perror("port 53"); return 1; }
	pthread_t a, b;
	pthread_create(&a, 0, over_udp, 0);
	pthread_create(&b, 0, over_tcp, 0);
	int init = res_init();
	printf("init %d servers %d search %s %s\n", init, _res.nscount, _res.dnsrch[0] ? _res.dnsrch[0] : "-", _res.dnsrch[0] && _res.dnsrch[1] ? _res.dnsrch[1] : "-");
	unsigned char r[4096];
	show("mx", r, res_query("mail.test", C_IN, T_MX, r, sizeof r));
	show("txt", r, res_query("mail.test", C_IN, T_TXT, r, sizeof r));
	show("not there", r, res_query("nothing.test", C_IN, T_MX, r, sizeof r));
	show("no such record", r, res_query("empty.test", C_IN, T_MX, r, sizeof r));
	show("server fails", r, res_query("fail.test", C_IN, T_MX, r, sizeof r));
	show("server refuses", r, res_query("refused.test", C_IN, T_MX, r, sizeof r));
	show("search", r, res_search("host", C_IN, T_TXT, r, sizeof r));
	show("search of a full name", r, res_search("mail.test.", C_IN, T_TXT, r, sizeof r));
	show("domain", r, res_querydomain("host", "lab.test", C_IN, T_TXT, r, sizeof r));
	show("too long for a datagram", r, res_query("big.test", C_IN, T_TXT, r, sizeof r));
	int got = res_query("mail.test", C_IN, T_TXT, r, 20);
	printf("small buffer %d\n", got > 0);
	unsigned char q[300];
	int n = res_mkquery(QUERY, "mail.test", C_IN, T_MX, 0, 0, 0, q, sizeof q);
	q[0] = 0x12; q[1] = 0x34;
	got = res_send(q, n, r, sizeof r);
	printf("send id %02x%02x\n", r[0], r[1]);
	show("send", r, got);
	got = res_query("silent.test", C_IN, T_MX, r, sizeof r);
	printf("silent: %d h_errno %d\n", got, h_errno);
	return 0;
}
