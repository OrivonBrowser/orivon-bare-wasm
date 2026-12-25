// Records of every kind from a browser with a resolver for them, through res_query, res_search and res_send, which ask
// the name server /etc/resolv.conf names. Linux cannot run it: the records are the fake browser's table.
// linux: no, the records are a fake browser's
// host: --members
// limit: 60
#include <arpa/inet.h>
#include <arpa/nameser.h>
#include <netdb.h>
#include <netinet/in.h>
#include <resolv.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void print_name(const unsigned char *base, const unsigned char *end, const unsigned char *at, const char *after)
{
	char name[256];
	if (dn_expand(base, end, at, name, sizeof name) < 0) strcpy(name, "?");
	printf("%s%s", name, after);
}

static void show(const char *label, const unsigned char *answer, int n)
{
	ns_msg m;
	ns_rr r;
	if (ns_initparse(answer, n, &m)) { printf("%s: unreadable\n", label); return; }
	printf("%s: rcode %d, %d records", label, ns_msg_getflag(m, ns_f_rcode), ns_msg_count(m, ns_s_an));
	for (int i = 0; i < ns_msg_count(m, ns_s_an) && i < 3; i++) {
		if (ns_parserr(&m, ns_s_an, i, &r)) break;
		const unsigned char *d = ns_rr_rdata(r);
		int length = ns_rr_rdlen(r);
		char text[64];
		printf(" |");
		switch (ns_rr_type(r)) {
		case ns_t_a: printf(" %s", inet_ntop(AF_INET, d, text, sizeof text)); break;
		case ns_t_mx: printf(" %u ", ns_get16(d)); print_name(ns_msg_base(m), ns_msg_end(m), d + 2, ""); break;
		case ns_t_srv: printf(" %u %u %u ", ns_get16(d), ns_get16(d + 2), ns_get16(d + 4)); print_name(ns_msg_base(m), ns_msg_end(m), d + 6, ""); break;
		case ns_t_ns: case ns_t_ptr: printf(" "); print_name(ns_msg_base(m), ns_msg_end(m), d, ""); break;
		case ns_t_soa: printf(" "); print_name(ns_msg_base(m), ns_msg_end(m), d, ""); break;
		case ns_t_txt: printf(" %.*s", d[0] > 12 ? 12 : d[0], d + 1); break;
		default: printf(" %d bytes of type %d", length, ns_rr_type(r));
		}
	}
	puts("");
}

static void query(const char *name, int type, int search)
{
	unsigned char answer[4096];
	int n = (search ? res_search : res_query)(name, ns_c_in, type, answer, sizeof answer);
	if (n < 0) { printf("%s %d: none, h_errno %d\n", name, type, h_errno); return; }
	char label[128];
	snprintf(label, sizeof label, "%s %d", name, type);
	show(label, answer, n);
}

int main(void)
{
	FILE *f = fopen("/etc/resolv.conf", "r");
	char line[128];
	while (f && fgets(line, sizeof line, f)) printf("conf %s", line);
	if (f) fclose(f);
	query("records.test", ns_t_mx, 0);
	query("records.test", ns_t_txt, 0);
	query("_sip._udp.records.test", ns_t_srv, 0);
	query("records.test", ns_t_ns, 0);
	query("records.test", ns_t_soa, 0);
	query("records.test", 257, 0);
	query("records.test", ns_t_naptr, 0);
	query("1.2.0.192.in-addr.arpa", ns_t_ptr, 0);
	query("big.records.test", ns_t_txt, 0);
	query("nx.test", ns_t_mx, 0);
	query("records.test", ns_t_loc, 0);
	query("records.test", ns_t_mx, 1);
	query("down.test", ns_t_mx, 0);
	query("slow.test", ns_t_mx, 0);
	unsigned char q[280], a[4096];
	int length = res_mkquery(0, "records.test", ns_c_in, ns_t_mx, 0, 0, 0, q, sizeof q);
	int n = res_send(q, length, a, sizeof a);
	printf("res_send %s\n", n > 12 && a[0] == q[0] && a[1] == q[1] ? "answers the query" : "fails");
	return 0;
}
