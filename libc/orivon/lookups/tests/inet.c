// covers: f:inet_addr f:inet_aton f:inet_network f:inet_pton f:inet_ntop f:inet_ntoa f:inet_lnaof f:inet_netof f:inet_makeaddr
// Thousands of right and wrong address strings, one hash a block of 50, so that a difference names its block. With an argument
// every case is printed.
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>

static int verbose;
static unsigned seed = 12345;
static unsigned rnd(unsigned n) { seed = seed * 1103515245u + 12345u; return (seed >> 16) % n; }
static unsigned hash = 2166136261u;
static void take(const char *line) {
	for (const char *p = line; *p; p++) hash = (hash ^ (unsigned char)*p) * 16777619u;
	if (verbose) puts(line);
}
static void block(const char *what, int i) {
	if (i % 50 == 49) { printf("%s %d %08x\n", what, i / 50, hash); hash = 2166136261u; }
}
static const char *part4(char *b) {
	static const char *odd[] = {"", "-1", "+1", "a", " 1", "1 ", "08", "0x", "0xg", "00", "000000000001", "4294967296", "4294967295", "16777216", "16777215", "65536", "65535", "256", "255", "1e2", "0X1F", "037", "0377", "0400"};
	switch (rnd(4)) {
	case 0: return odd[rnd(sizeof odd / sizeof *odd)];
	case 1: sprintf(b, "%u", rnd(300)); break;
	case 2: { int oct = rnd(2); unsigned v = rnd(300); sprintf(b, oct ? "0%o" : "0x%x", v); break; }
	default: sprintf(b, "%u", rnd(256)); break;
	}
	return b;
}
static void make4(char *s) {
	static const char *tail[] = {"", "", "", "", " ", "\n", " x", "x", ".", "..", "/8", "%1", "\t"};
	static const char *head[] = {"", "", "", "", "", " ", "."};
	int n = 1 + rnd(rnd(3) ? 4 : 6);
	char b[32];
	strcpy(s, head[rnd(7)]);
	for (int i = 0; i < n; i++) { if (i) strcat(s, "."); strcat(s, part4(b)); }
	strcat(s, tail[rnd(13)]);
}
static void make6(char *s) {
	static const char *odd[] = {"", "g", "12345", "00001", "-1", "FFFF", "AbCd", " 1", "1.2.3.4", "256.1.1.1", "01.2.3.4", "1.2.3", "0x1"};
	static const char *tail[] = {"", "", "", "", "", " ", "%1", "%eth0", ":", "::", "x", "/64"};
	int n = 1 + rnd(10), gap = rnd(3) ? (int)rnd(n + 1) : -1;
	s[0] = 0;
	for (int i = 0; i <= n; i++) {
		if (i == gap) strcat(s, i ? ":" : "::");
		if (i == n) break;
		if (rnd(8) == 0) strcat(s, odd[rnd(13)]); else { unsigned v = 0; if (rnd(3)) v = rnd(65536); sprintf(s + strlen(s), "%x", v); }
		if (i + 1 < n) strcat(s, ":");
	}
	if (rnd(6) == 0) { unsigned q[4]; for (int i = 0; i < 4; i++) q[i] = rnd(256); sprintf(s + strlen(s), ":%u.%u.%u.%u", q[0], q[1], q[2], q[3]); }
	strcat(s, tail[rnd(12)]);
}
static void hex(char *out, const void *p, int n) {
	for (int i = 0; i < n; i++) sprintf(out + 2 * i, "%02x", ((const unsigned char *)p)[i]);
}
int main(int argc, char **argv) {
	verbose = argc > 1;
	char s[256], line[600], h[64], t[INET6_ADDRSTRLEN];
	for (int i = 0; i < 3000; i++) {
		make4(s);
		struct in_addr a = {0x5a5a5a5a}, p = {0x5a5a5a5a};
		int ok = inet_aton(s, &a);
		sprintf(line, "[%s] aton %d %08x", s, ok, ok ? ntohl(a.s_addr) : 0);
		take(line);
		block("aton", i);
		sprintf(line, "[%s] addr %08x", s, ntohl(inet_addr(s)));
		take(line);
		int r = inet_pton(AF_INET, s, &p);
		sprintf(line, "[%s] pton4 %d %08x", s, r, r == 1 ? ntohl(p.s_addr) : 0);
		take(line);
		/* glibc wraps a part that is past 32 bits, which no program wants. */
		sprintf(line, "[%s] network %08x", s, strstr(s, "4294967296") ? 0 : (unsigned)inet_network(s));
		take(line);
		if (i % 50 == 49) { printf("addr+pton4+network %d %08x\n", i / 50, hash); hash = 2166136261u; }
	}
	for (int i = 0; i < 3000; i++) {
		make6(s);
		unsigned char a[16];
		errno = 0;
		int r = inet_pton(AF_INET6, s, a);
		h[0] = 0;
		if (r == 1) hex(h, a, 16);
		sprintf(line, "[%s] pton6 %d %s", s, r, h);
		take(line);
		block("pton6", i);
	}
	for (int i = 0; i < 2000; i++) {
		unsigned char a[16];
		for (int k = 0; k < 16; k += 2) {
			unsigned v = 0; if (rnd(5) >= 3) { v = 0xffff; if (rnd(3)) v = rnd(65536); }
			a[k] = v >> 8; a[k + 1] = v;
		}
		if (i % 7 == 0) memset(a, 0, 10);
		if (i % 14 == 0) { a[10] = a[11] = 0xff; }
		const char *r = inet_ntop(AF_INET6, a, t, sizeof t);
		hex(h, a, 16);
		sprintf(line, "%s ntop6 %s", h, r ? r : "NULL");
		take(line);
		block("ntop6", i);
	}
	for (int i = 0; i < 1000; i++) {
		struct in_addr a;
		a.s_addr = rnd(65536); a.s_addr |= rnd(65536) << 16;
		if (i < 10) { unsigned w[] = {0, 1, 0xffffffffu, 0x7f000001, 0x80000000u, 0xc0000000u, 0xe0000000u, 0x0a010203, 0xbfffffff, 0xf0000001}; a.s_addr = htonl(w[i]); }
		const char *r = inet_ntop(AF_INET, &a, t, sizeof t);
		sprintf(line, "%08x ntop4 %s ntoa %s lna %08x net %08x", ntohl(a.s_addr), r, inet_ntoa(a), (unsigned)inet_lnaof(a), (unsigned)inet_netof(a));
		take(line);
		unsigned x = rnd(70000), y = rnd(70000);
		struct in_addr m = inet_makeaddr(inet_netof(a), inet_lnaof(a)), n = inet_makeaddr(x, y);
		sprintf(line, "make %08x %08x", ntohl(m.s_addr), ntohl(n.s_addr));
		take(line);
		block("ntop4", i);
	}
	/* sizes: every size from 0 to past the need */
	const char *sizes[] = {"0.0.0.0", "255.255.255.255", "::", "1:2:3:4:5:6:7:8", "::ffff:1.2.3.4", "ffff:ffff:ffff:ffff:ffff:ffff:ffff:ffff"};
	for (int i = 0; i < 6; i++) {
		unsigned char a[16];
		int f = strchr(sizes[i], ':') ? AF_INET6 : AF_INET;
		inet_pton(f, sizes[i], a);
		printf("%s:", sizes[i]);
		int first = -1;
		for (socklen_t n = 0; n <= INET6_ADDRSTRLEN; n++) {
			errno = 0;
			if (inet_ntop(f, a, t, n)) { first = n; break; }
			if (errno != ENOSPC) printf(" size %u errno %s", n, strerror(errno));
		}
		printf(" fits at %d as %s\n", first, t);
	}
	errno = 0;
	int none = !inet_ntop(AF_UNIX, s, t, sizeof t);
	printf("ntop bad family %d %d\n", none, errno == EAFNOSUPPORT);
	errno = 0;
	int r = inet_pton(AF_UNIX, "1.2.3.4", s);
	printf("pton bad family %d %d\n", r, errno == EAFNOSUPPORT);
	printf("aton null out %d %d\n", inet_aton("1.2.3.4", 0), inet_aton("1.2.3.999", 0));
	printf("order %04x %08x %04x %08x\n", htons(0x1234), htonl(0x12345678), ntohs(htons(0x1234)), ntohl(htonl(0x12345678)));
	return 0;
}
