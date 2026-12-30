// Addresses, hardware addresses and the resolver.
// build: fork
// covers: f:dn_expand f:dn_skipname f:ether_aton f:ether_aton_r f:ether_ntoa f:ether_ntoa_r f:inet_lnaof f:inet_netof f:inet_network f:inet_ntoa
// covers: f:res_init
#include <netdb.h>
#include <arpa/inet.h>
#include <arpa/nameser.h>
#include <netinet/ether.h>
#include <netinet/in.h>
#include <resolv.h>
#include <stdio.h>
#include <string.h>

static void query(const char *name, int type)
{
	unsigned char answer[1024];
	ns_msg message;
	ns_rr record;
	int n = res_query(name, ns_c_in, type, answer, sizeof answer);
	printf("query %s %d: ", name, type);
	if (n < 0) {
		printf("none, h_errno %d\n", h_errno);
		return;
	}
	if (ns_initparse(answer, n, &message)) {
		puts("unreadable");
		return;
	}
	int found = 0;
	for (int i = 0; i < ns_msg_count(message, ns_s_an); i++) {
		if (ns_parserr(&message, ns_s_an, i, &record)) break;
		char text[64];
		if (ns_rr_type(record) == ns_t_a && !found++) printf("%s ", inet_ntop(AF_INET, ns_rr_rdata(record), text, sizeof text));
		if (ns_rr_type(record) == ns_t_aaaa && !found++) printf("%s ", inet_ntop(AF_INET6, ns_rr_rdata(record), text, sizeof text));
	}
	printf("rcode %d answered %d reply %d\n", ns_msg_getflag(message, ns_f_rcode), found > 0, ns_msg_getflag(message, ns_f_qr));
}

int main(void)
{
	struct in_addr a;
	inet_aton("10.1.2.3", &a);
	printf("lnaof %u netof %u\n", inet_lnaof(a), inet_netof(a));
	a = inet_makeaddr(10, 66051);
	printf("makeaddr %s\n", inet_ntoa(a));
	printf("network %u %u %d\n", inet_network("192.168"), inet_network("0x7f.0.0.1"), inet_network("nope") == (in_addr_t)-1);

	struct ether_addr *e = ether_aton("0:1a:2B:3c:4d:5e");
	printf("ether %s\n", e ? ether_ntoa(e) : "-");
	struct ether_addr mine;
	char text[32];
	printf("ether_r %s %d\n", ether_aton_r("ff:ff:ff:ff:ff:ff", &mine) ? ether_ntoa_r(&mine, text) : "-", !ether_aton("no"));
	char host[256];
	printf("unlisted %d %d\n", ether_hostton("no-such-host", &mine) != 0, ether_ntohost(host, &mine) != 0);

	unsigned char name[256];
	char back[256];
	int n = dn_comp("www.example.com", name, sizeof name, 0, 0);
	printf("dn_comp %d skip %d expand %d %s\n", n, dn_skipname(name, name + n), dn_expand(name, name + n, name, back, sizeof back), back);

	unsigned char q[512];
	n = res_mkquery(ns_o_query, "example.com", ns_c_in, ns_t_mx, 0, 0, 0, q, sizeof q);
	printf("mkquery %d flags %d count %d\n", n, q[2] & 1, q[5]);
	printf("init %d ninit set %d\n", res_init(), !!(_res.options & RES_INIT));
	struct __res_state state;
	printf("ninit %d\n", res_ninit(&state));
	// The dot keeps a search domain of the network from answering for it.
	query("no-such-name.invalid.", ns_t_a);
	herror("herror prints");
	return 0;
}
