// libresolv's names between text and wire form, times to live, networks and base 64: many made-up inputs against what Linux answers.
// native: -lresolv
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <arpa/nameser.h>
#include <errno.h>
#include <netinet/in.h>
#include <resolv.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned seed = 1;
static unsigned next(unsigned below)
{
	seed = seed * 1103515245u + 12345u;
	return (seed >> 8) % below;
}

static unsigned long long sum;
static void add(const void *p, size_t n)
{
	const unsigned char *c = p;
	while (n--) sum = (sum ^ *c++) * 1099511628211ull;
}
static void number(long n)
{
	long long wide = n;
	add(&wide, sizeof wide);
}
static void failed(long r) { number(r); if (r < 0) add(strerrorname_np(errno), 4); }
static void say(const char *what)
{
	printf("%s %016llx\n", what, sum);
	sum = 14695981039346656037ull;
}

static void text(char *to, const char *from, int most)
{
	int n = next(most), choices = strlen(from);
	while (n--) *to++ = from[next(choices)];
	*to = 0;
}

int main(void)
{
	char t[1200], u[1200];
	unsigned char b[1200], c[1200];
	sum = 14695981039346656037ull;
	static const char *plain[] = { "example.com", "example.com.", ".", "", "..", "a..b", "a\\.b.c", "\\065bc", "\\256", "\\06", "x\\", "WWW.Example.COM",
		"a$b@c(d)e;f\"g\\\\h", "tab\there", "-x.y", "_srv._tcp.x" };
	for (int i = 0; i < 16; i++) {
		errno = 0;
		int r = ns_name_pton(plain[i], b, sizeof b);
		printf("[%s] %d", plain[i], r);
		if (r >= 0) {
			int n = ns_name_ntop(b, t, sizeof t);
			printf(" %d [%s]", n, t);
			n = ns_name_ntol(b, c, sizeof c);
			ns_name_ntop(c, t, sizeof t);
			printf(" %d [%s]", n, t);
		} else printf(" %s", strerrorname_np(errno));
		printf(" host %d owner %d mail %d any %d\n", !!res_hnok(plain[i]), !!res_ownok(plain[i]), !!res_mailok(plain[i]), !!res_dnok(plain[i]));
	}
	for (int i = 0; i < 40000; i++) {
		text(t, i & 1 ? "ab.\\-09 _*" : "abcdefgh.", i % 7 ? 30 : 300);
		size_t room = next(4) ? sizeof b : next(40);
		int r = ns_name_pton(t, b, room);
		failed(r);
		number(!!res_hnok(t) | !!res_ownok(t) << 1 | !!res_mailok(t) << 2 | !!res_dnok(t) << 3);
		if (r < 0) continue;
		size_t whole = 0;
		while (b[whole]) whole += b[whole] + 1;
		add(b, whole + 1);
		room = next(4) ? sizeof u : next(40);
		r = ns_name_ntop(b, u, room);
		failed(r);
		if (r >= 0) add(u, r);
		r = ns_name_ntol(b, c, sizeof c);
		number(r);
		add(c, r);
	}
	say("pton, ntop, ntol, res_*ok");

	// Messages of names, each pointing at those before it.
	for (int i = 0; i < 3000; i++) {
		const unsigned char *known[12], **last = known + next(11) + 1;
		int at = 12, size = next(3) ? 1024 : 60 + next(100), n = 2 + next(8), starts[12];
		memset(b, 0, sizeof b);
		known[0] = b;
		known[1] = 0;
		for (int k = 0; k < n; k++) {
			char one[4][16];
			for (int w = 0; w < 4; w++) sprintf(one[w], "%s", (const char *[]){ "a", "bb", "www", "Mail", "example", "org", "EXAMPLE", "x1" }[next(8)]);
			sprintf(t, "%s.%s.%s.%s", one[0], one[1], one[2], one[3]);
			int r = ns_name_compress(t, b + at, size - at, known, last);
			failed(r);
			starts[k] = at;
			if (r < 0) { n = k; break; }
			add(b + at, r);
			at += r;
		}
		for (int k = 0; k < n; k++) {
			int r = ns_name_unpack(b, b + at, b + starts[k], c, next(5) ? sizeof c : next(30));
			failed(r);
			if (r >= 0 && ns_name_ntop(c, u, sizeof u) > 0) add(u, strlen(u));
			const unsigned char *place = b + starts[k];
			number(ns_name_skip(&place, b + at));
			number(place - b);
		}
		// And what a wrong message does.
		for (int k = 12; k < 40; k++) b[k] = next(3) ? next(8) : next(256);
		int r = ns_name_unpack(b, b + 40, b + 12, c, sizeof c);
		failed(r);
		const unsigned char *place = b + 12;
		failed(ns_name_skip(&place, b + 40));
	}
	say("pack, unpack, skip");

	for (int i = 0; i < 40000; i++) {
		text(t, "aAbB.\\", 8);
		text(u, "aAbB.\\", 6);
		number(ns_samename(t, u));
		number(!!ns_samedomain(t, u));
		number(!!ns_subdomain(t, u));
		char canon[12];
		int r = ns_makecanon(t, canon, next(12));
		failed(r);
		if (!r) add(canon, strlen(canon));
	}
	say("samename, samedomain, subdomain, makecanon");

	unsigned long ttls[] = { 0, 1, 59, 60, 61, 3600, 86400, 90061, 604800, 694861, 2147483647 };
	for (int i = 0; i < 11; i++) {
		unsigned long back = 5;
		int n = ns_format_ttl(ttls[i], t, sizeof t), r = ns_parse_ttl(t, &back);
		printf("%lu %d %s %d %d\n", ttls[i], n, t, r, back == ttls[i]);
	}
	for (int i = 0; i < 40000; i++) {
		unsigned long v = 0;
		text(t, "0123wdhmsWDHMSx ", 7);
		int r = ns_parse_ttl(t, &v);
		number(r);
		if (!r) number((int)v);
		if (i < 3000) {
			unsigned long ttl = next(100000000);
			r = ns_format_ttl(ttl, t, next(20));
			number(r);
			if (r >= 0) add(t, r);
		}
	}
	say("format_ttl, parse_ttl");

	static const char *nets[] = { "10", "10.1", "192.168.1", "192.168.1/24", "10/8", "224", "224.1", "240.1.2.3", "128.5", "0x0a01", "0xabc", "0x", "10.", "1.2.3.4.5",
		"256", "10/33", "10/", "10/8x", "", "a", "10/0", "1.2.3.4/32", "10.1/4" };
	for (int i = 0; i < 23; i++) {
		memset(b, 0xee, 8);
		errno = 0;
		int r = inet_net_pton(AF_INET, nets[i], b, 4);
		printf("[%s] %d %s", nets[i], r, r < 0 ? strerrorname_np(errno) : "");
		if (r >= 0) printf("%02x%02x%02x%02x", b[0], b[1], b[2], b[3]);
		printf("\n");
	}
	for (int i = 0; i < 40000; i++) {
		text(t, "0123459/./.x", 12);
		memset(b, 0, 8);
		failed(inet_net_pton(AF_INET, t, b, next(6)));
		for (int k = 0; k < 4; k++) b[k] = next(256);
		int bits = (int)next(35) - 1;
		char *r = inet_net_ntop(AF_INET, b, bits, u, next(24));
		if (r) add(r, strlen(r));
		else add(strerrorname_np(errno), 4);
	}
	say("inet_net_pton, inet_net_ntop");
	errno = 0;
	int other = inet_net_pton(AF_UNIX, "10", b, 4);
	printf("another family %d %s\n", other, strerrorname_np(errno));

	for (int i = 0; i < 20000; i++) {
		int n = next(40);
		for (int k = 0; k < n; k++) b[k] = next(256);
		int r = b64_ntop(b, n, t, next(3) ? sizeof t : next(60));
		number(r);
		if (r < 0) continue;
		add(t, r + 1);
		memset(c, 0, sizeof c);
		r = b64_pton(t, c, next(3) ? sizeof c : next(50));
		number(r);
		if (r > 0) add(c, r);
		if (r >= 0 && next(2)) number(b64_pton(t, 0, 0));
		text(t, "QUJD =\n+/=-", 12);
		memset(c, 0, sizeof c);
		r = b64_pton(t, c, sizeof c);
		number(r);
		if (r > 0) add(c, r);
	}
	say("base 64");
	return 0;
}
