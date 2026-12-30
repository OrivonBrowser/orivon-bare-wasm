// covers: f:dn_comp f:dn_expand f:dn_skipname f:ns_initparse f:ns_parserr f:ns_name_uncompress f:ns_skiprr f:ns_get16 f:ns_get32 f:ns_put16 f:ns_put32 f:res_mkquery f:res_init
// A DNS message built by hand, read by every call that takes one apart, and cut short at every length.
#include <arpa/nameser.h>
#include <errno.h>
#include <netinet/in.h>
#include <resolv.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned char m[512];
static int len;
static void b1(int v) { m[len++] = v; }
static void b2(int v) { b1(v >> 8); b1(v); }
static void b4(unsigned v) { b2(v >> 16); b2(v); }
static void label(const char *s) { b1(strlen(s)); while (*s) b1(*s++); }

int main(void) {
	b2(0x1234); b2(0x8180); b2(1); b2(2); b2(1); b2(1);
	label("www"); label("example"); label("com"); b1(0); b2(1); b2(1);
	b2(0xc00c); b2(5); b2(1); b4(3600); b2(6); label("web"); b2(0xc010);
	int second = len;
	b1(0xc0); b1(len - 7); b2(1); b2(1); b4(0x80000000u); b2(4); b1(93); b1(184); b1(216); b1(34);
	b2(0xc010); b2(2); b2(1); b4(60); b2(5); label("ns"); b2(0xc010);
	b1(0); b2(41); b2(4096); b4(0); b2(0);

	ns_msg h;
	int r = ns_initparse(m, len, &h);
	printf("initparse %d id %u counts %d %d %d %d flags qr %d rd %d ra %d rcode %d opcode %d\n", r, ns_msg_id(h), ns_msg_count(h, ns_s_qd), ns_msg_count(h, ns_s_an), ns_msg_count(h, ns_s_ns), ns_msg_count(h, ns_s_ar),
		ns_msg_getflag(h, ns_f_qr), ns_msg_getflag(h, ns_f_rd), ns_msg_getflag(h, ns_f_ra), ns_msg_getflag(h, ns_f_rcode), ns_msg_getflag(h, ns_f_opcode));
	printf("base %d end %d size %d\n", ns_msg_base(h) == m, ns_msg_end(h) == m + len, (int)ns_msg_size(h));
	for (int s = 0; s < 4; s++) {
		for (int i = 0; i <= ns_msg_count(h, (ns_sect)s); i++) {
			ns_rr rr;
			errno = 0;
			if (ns_parserr(&h, (ns_sect)s, i, &rr)) { printf("sect %d rr %d: end %d\n", s, i, errno == ENODEV); continue; }
			printf("sect %d rr %d: %s type %d class %d ttl %u rdlen %d off %d\n", s, i, ns_rr_name(rr), ns_rr_type(rr), ns_rr_class(rr), ns_rr_ttl(rr), ns_rr_rdlen(rr), s ? (int)(ns_rr_rdata(rr) - m) : -1);
			if (s && (ns_rr_type(rr) == 5 || ns_rr_type(rr) == 2)) {
				char n[NS_MAXDNAME];
				int u = dn_expand(m, m + len, ns_rr_rdata(rr), n, sizeof n);
				printf("  target %d %s\n", u, n);
			}
		}
	}
	{
		ns_rr rr;
		int a = ns_parserr(&h, ns_s_an, 1, &rr), b = ns_parserr(&h, ns_s_an, 0, &rr);
		printf("out of order %d %d %s\n", a, b, ns_rr_name(rr));
		errno = 0;
		a = ns_parserr(&h, ns_s_an, -2, &rr);
		printf("negative %d %d\n", a, errno == ENODEV);
	}
	printf("skiprr all %d\n", ns_skiprr(m + 12, m + len, ns_s_qd, 1));
	int q = ns_skiprr(m + 12, m + len, ns_s_qd, 1);
	printf("skiprr answers %d\n", ns_skiprr(m + 12 + q, m + len, ns_s_an, 2));
	errno = 0;
	int k = ns_skiprr(m + 12 + q, m + 12 + q + 3, ns_s_an, 1);
	printf("skiprr short %d %d\n", k, errno == EMSGSIZE);
	int ok = 0, bad = 0;
	for (int n = 0; n < len; n++) {
		unsigned char *copy = malloc(n ? n : 1);
		memcpy(copy, m, n);
		ns_msg t;
		errno = 0;
		if (ns_initparse(copy, n, &t)) bad += errno == EMSGSIZE; else ok++;
		free(copy);
	}
	printf("cut short: %d accepted %d refused\n", ok, bad);
	{
		unsigned char more[600];
		memcpy(more, m, len);
		more[len] = 0;
		ns_msg t;
		errno = 0;
		int a = ns_initparse(more, len + 1, &t);
		printf("trailing byte %d %d\n", a, errno == EMSGSIZE);
	}
	char n[NS_MAXDNAME];
	r = dn_expand(m, m + len, m + second, n, sizeof n);
	printf("expand pointer %d %s\n", r, n);
	r = dn_expand(m, m + len, m + 12, n, sizeof n);
	printf("expand plain %d %s\n", r, n);
	for (int size = 0; size <= 20; size++) {
		int u = dn_expand(m, m + len, m + 12, n, size);
		if (u > 0) { printf("expand fits %d\n", size); break; }
	}
	r = ns_name_uncompress(m, m + len, m + second, n, sizeof n);
	printf("uncompress %d %s\n", r, n);
	errno = 0;
	r = ns_name_uncompress(m, m + len, m + second, n, 4);
	printf("uncompress small %d %d\n", r, errno == EMSGSIZE);
	printf("skipname %d %d %d\n", dn_skipname(m + 12, m + len), dn_skipname(m + second, m + len), dn_skipname(m + 12, m + 14));
	{
		unsigned char loop[16] = {0};
		loop[12] = 0xc0; loop[13] = 12;
		printf("expand loop %d\n", dn_expand(loop, loop + 16, loop + 12, n, sizeof n));
		loop[12] = 0xc0; loop[13] = 200;
		printf("expand outside %d\n", dn_expand(loop, loop + 16, loop + 12, n, sizeof n));
		loop[12] = 0x80;
		printf("expand bad label %d\n", dn_expand(loop, loop + 16, loop + 12, n, sizeof n));
		unsigned char root[1] = {0};
		int u = dn_expand(root, root + 1, root, n, sizeof n);
		printf("expand root %d [%s]\n", u, n);
	}
	{
		const char *names[] = {"", ".", "a", "a.", "www.example.com", "a..b", "x\\.y.z", "\\065bc", "example.com.", "-_.com"};
		for (int i = 0; i < 10; i++) {
			unsigned char out[300];
			int u = dn_comp(names[i], out, sizeof out, 0, 0);
			printf("comp [%s] %d:", names[i], u);
			for (int j = 0; j < u; j++) printf(" %02x", out[j]);
			puts("");
		}
		char l63[80], l64[80], big[300];
		memset(l63, 'a', 63); l63[63] = 0;
		memset(l64, 'a', 64); l64[64] = 0;
		unsigned char out[600];
		printf("label 63 %d 64 %d\n", dn_comp(l63, out, sizeof out, 0, 0), dn_comp(l64, out, sizeof out, 0, 0));
		big[0] = 0;
		for (int i = 0; i < 4; i++) { strcat(big, l63); strcat(big, "."); }
		printf("too long %d\n", dn_comp(big, out, sizeof out, 0, 0));
		printf("no room %d\n", dn_comp("abc.de", out, 7, 0, 0));
		printf("room %d\n", dn_comp("abc.de", out, 8, 0, 0));
		unsigned char msg[200] = {0}, *ptrs[10] = {msg}, **last = ptrs + 10;
		int a = dn_comp("www.example.com", msg + 12, 100, ptrs, last);
		int b = dn_comp("mail.example.com", msg + 12 + a, 100, ptrs, last);
		int c = dn_comp("www.example.com", msg + 12 + a + b, 100, ptrs, last);
		printf("compressed %d %d %d\n", a, b, c);
		char back[NS_MAXDNAME];
		int u = dn_expand(msg, msg + sizeof msg, msg + 12 + a, back, sizeof back);
		printf("back %d %s\n", u, back);
	}
	{
		unsigned char p[8] = {0x81, 0x82, 0x83, 0x84};
		printf("get16 %u get32 %lu\n", ns_get16(p), (unsigned long)ns_get32(p));
		ns_put16(0x12345, p + 4);
		printf("put16 %02x %02x %02x\n", p[4], p[5], p[6]);
		ns_put32(0xfedcba98u, p);
		printf("put32 %02x %02x %02x %02x %02x\n", p[0], p[1], p[2], p[3], p[4]);
	}
	{
		unsigned char out[300];
		int u = res_mkquery(ns_o_query, "www.example.com", ns_c_in, ns_t_mx, 0, 0, 0, out, sizeof out);
		printf("mkquery %d:", u);
		for (int i = 2; i < u; i++) printf(" %02x", out[i]);
		puts("");
		printf("mkquery dot %d root %d\n", res_mkquery(0, "a.b.", 1, 1, 0, 0, 0, out, sizeof out), res_mkquery(0, ".", 1, 1, 0, 0, 0, out, sizeof out));
		printf("mkquery small %d %d\n", res_mkquery(0, "a.b", 1, 1, 0, 0, 0, out, 20), res_mkquery(0, "a.b", 1, 1, 0, 0, 0, out, 21));
		printf("mkquery bad %d\n", res_mkquery(0, "a..b", 1, 1, 0, 0, 0, out, sizeof out) < 0);
		printf("res_init %d\n", res_init());
		printf("options init %d\n", (_res.options & RES_INIT) != 0);
	}
	return 0;
}
