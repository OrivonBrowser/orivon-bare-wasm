// covers: f:getprotobyname f:getprotobynumber f:getprotoent f:setprotoent
// build: eh
#include <netdb.h>
#include <stdio.h>
#include <string.h>

int main(void) {
	const char *names[] = { "ip", "hopopt", "icmp", "tcp", "udp", "nothing", "" };
	for (int i = 0; i < 7; i++) {
		struct protoent *p = getprotobyname(names[i]);
		if (p) printf("%s: %d\n", names[i], p->p_proto);
		else printf("%s: none\n", names[i]);
	}
	// Protocol 0 has two names: a number finds the first.
	printf("number 0: %s\n", getprotobynumber(0)->p_name);
	setprotoent(1);
	for (int i = 0; i < 3; i++) {
		struct protoent *p = getprotoent();
		printf("entry %d: %s %d\n", i, p->p_name, p->p_proto);
	}
	endprotoent();
	printf("unknown number: %s\n", getprotobynumber(253) ? "found" : "none");
	return 0;
}
