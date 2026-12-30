// covers: f:res_query f:res_search f:res_querydomain f:res_send f:res_init f:dn_expand f:ns_initparse f:ns_parserr f:herror
// limit: 120
// host: --members
// What the resolver calls answer for names the computer knows by itself, so that no name server's answer is in the output.
// linux: no, Linux sends even localhost to a name server, and a test computer may have none
#include <arpa/inet.h>
#include <arpa/nameser.h>
#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <pthread.h>
#include <resolv.h>
#include <stdio.h>
#include <string.h>

static void answer(const char *what, const unsigned char *m, int n, int room) {
	printf("%s: %s", what, n < 0 ? "none" : "answer");
	if (n < 0) { printf(" h_errno %d\n", h_errno); return; }
	ns_msg h;
	if (ns_initparse(m, n < room ? n : room, &h)) { printf(" unreadable fits %d\n", n <= room); return; }
	printf(" qr %d rcode %d q %d an %d ns %d ar %d", ns_msg_getflag(h, ns_f_qr), ns_msg_getflag(h, ns_f_rcode), ns_msg_count(h, ns_s_qd), ns_msg_count(h, ns_s_an), ns_msg_count(h, ns_s_ns), ns_msg_count(h, ns_s_ar));
	ns_rr rr;
	if (ns_msg_count(h, ns_s_qd) && !ns_parserr(&h, ns_s_qd, 0, &rr)) printf(" asked %s %d", ns_rr_name(rr), ns_rr_type(rr));
	for (int i = 0; i < ns_msg_count(h, ns_s_an) && !ns_parserr(&h, ns_s_an, i, &rr); i++) {
		char b[INET6_ADDRSTRLEN] = "?";
		if (ns_rr_type(rr) == ns_t_a) inet_ntop(AF_INET, ns_rr_rdata(rr), b, sizeof b);
		if (ns_rr_type(rr) == ns_t_aaaa) inet_ntop(AF_INET6, ns_rr_rdata(rr), b, sizeof b);
		printf(" [%s %d %s]", ns_rr_name(rr), ns_rr_type(rr), b);
	}
	puts("");
}
static void *many(void *arg) {
	long bad = 0;
	for (int i = 0; i < 20; i++) {
		unsigned char m[512];
		bad += res_query("localhost", ns_c_in, ns_t_a, m, sizeof m) < 0;
	}
	return (void *)bad;
}
int main(void) {
	unsigned char m[1024], q[512];
	printf("res_init %d init %d\n", res_init(), (_res.options & RES_INIT) != 0);
	answer("query A", m, res_query("localhost", ns_c_in, ns_t_a, m, sizeof m), sizeof m);
	answer("search A", m, res_search("localhost", ns_c_in, ns_t_a, m, sizeof m), sizeof m);
	answer("querydomain A", m, res_querydomain("localhost", 0, ns_c_in, ns_t_a, m, sizeof m), sizeof m);
	answer("query dot", m, res_query("localhost.", ns_c_in, ns_t_a, m, sizeof m), sizeof m);
	answer("query invalid", m, res_query("nothing.invalid", ns_c_in, ns_t_a, m, sizeof m), sizeof m);
	answer("search invalid", m, res_search("nothing.invalid", ns_c_in, ns_t_a, m, sizeof m), sizeof m);
	answer("querydomain invalid", m, res_querydomain("nothing", "invalid", ns_c_in, ns_t_a, m, sizeof m), sizeof m);
	int n = res_mkquery(ns_o_query, "localhost", ns_c_in, ns_t_a, 0, 0, 0, q, sizeof q);
	int r = res_send(q, n, m, sizeof m);
	answer("send", m, r, sizeof m);
	printf("send id kept %d\n", r > 2 && m[0] == q[0] && m[1] == q[1]);
	memset(m, 0x55, sizeof m);
	r = res_query("localhost", ns_c_in, ns_t_a, m, 20);
	printf("small: longer %d untouched %d\n", r > 20 || r < 0, m[20] == 0x55);
	printf("long name %d\n", res_query("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa.invalid", ns_c_in, ns_t_a, m, sizeof m) < 0);
	printf("empty labels %d\n", res_query("a..b", ns_c_in, ns_t_a, m, sizeof m) < 0);
	pthread_t t[16];
	long bad = 0;
	for (int i = 0; i < 16; i++) pthread_create(&t[i], 0, many, 0);
	for (int i = 0; i < 16; i++) { void *v; pthread_join(t[i], &v); bad += (long)v; }
	printf("16 threads bad %ld\n", bad);
	return 0;
}
