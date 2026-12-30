// covers: f:ether_aton f:ether_aton_r f:ether_ntoa f:ether_ntoa_r f:ether_line f:ether_hostton f:ether_ntohost
// Ethernet addresses as text both ways, over right and wrong strings, and a line of /etc/ethers taken apart.
#include <netinet/ether.h>
#include <stdio.h>
#include <string.h>

static void show(const struct ether_addr *a) {
	if (!a) { puts("NULL"); return; }
	for (int i = 0; i < 6; i++) printf("%02x", a->ether_addr_octet[i]);
	puts("");
}
int main(void) {
	const char *s[] = {"00:11:22:33:44:55", "0:1:2:3:4:5", "ff:FF:aB:Cd:eF:0f", "00:11:22:33:44", "00:11:22:33:44:55:66", "00:11:22:33:44:55 ",
		"00:11:22:33:44:55x", "000:11:22:33:44:55", "00-11-22-33-44-55", "0011.2233.4455", "001122334455", "gg:11:22:33:44:55", "",
		":::::", " 00:11:22:33:44:55", "0x0:1:2:3:4:5", "100:1:2:3:4:5", "-1:1:2:3:4:5", "+1:1:2:3:4:5", "00::22:33:44:55", "0:1:2:3:4:ff", "0:1:2:3:4:100"};
	for (int i = 0; i < (int)(sizeof s / sizeof *s); i++) {
		printf("[%s] aton ", s[i]);
		show(ether_aton(s[i]));
		struct ether_addr a, *r = ether_aton_r(s[i], &a);
		printf("[%s] aton_r %d ", s[i], r == &a);
		show(r);
	}
	for (int i = 0; i < 256; i += 15) {
		struct ether_addr a = {{i, 0, 1, 16, 255, 255 - i}};
		char b[32];
		char *r = ether_ntoa_r(&a, b);
		printf("ntoa %s %s %d\n", ether_ntoa(&a), r, r == b);
		struct ether_addr back;
		printf("back %d\n", ether_aton_r(b, &back) && !memcmp(&a, &back, 6));
	}
	const char *l[] = {"00:11:22:33:44:55 alpha", "0:1:2:3:4:5\tbeta\n", "00:11:22:33:44:55   gamma # note", "00:11:22:33:44:55 delta epsilon",
		"00:11:22:33:44:55", "00:11:22:33:44:55 ", "# 00:11:22:33:44:55 x", "", "zz alpha", "00:11:22:33:44:55 h#c", "  00:11:22:33:44:55 lead"};
	for (int i = 0; i < 11; i++) {
		struct ether_addr a = {{0}};
		char h[256] = "-";
		int r = ether_line(l[i], &a, h);
		printf("line %d: %d %s ", i, r != 0, r ? "" : h);
		show(r ? 0 : &a);
	}
	struct ether_addr a;
	char h[256];
	printf("hostton %d\n", ether_hostton("nosuchhost-xyz", &a) != 0);
	struct ether_addr z = {{9, 8, 7, 6, 5, 4}};
	printf("ntohost %d\n", ether_ntohost(h, &z) != 0);
	return 0;
}
