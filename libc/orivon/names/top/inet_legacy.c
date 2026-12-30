// The classful parts of an IPv4 address, and numbers-and-dots in the computer's own order.
#include <arpa/inet.h>
#include <stdlib.h>
#include <ctype.h>

static int host_bits(uint32_t host)
{
	return host >> 31 == 0 ? 24 : host >> 30 == 2 ? 16 : 8;
}

struct in_addr inet_makeaddr(in_addr_t net, in_addr_t local)
{
	uint32_t host;
	if (net < 128) host = net << 24 | (local & 0xffffff);
	else if (net < 65536) host = net << 16 | (local & 0xffff);
	else if (net < 16777216) host = net << 8 | (local & 0xff);
	else host = net | local;
	return (struct in_addr){ htonl(host) };
}

in_addr_t inet_lnaof(struct in_addr in)
{
	uint32_t host = ntohl(in.s_addr);
	return host & ((1u << host_bits(host)) - 1);
}

in_addr_t inet_netof(struct in_addr in)
{
	uint32_t host = ntohl(in.s_addr);
	return host >> host_bits(host);
}

// Each part is one byte of the result, the last one the lowest: "192.168" is 0xc0a8.
in_addr_t inet_network(const char *s)
{
	uint32_t result = 0;
	for (int parts = 0; parts < 4; parts++) {
		if (!isdigit((unsigned char)*s)) return -1;
		char *end;
		unsigned long part = strtoul(s, &end, 0);
		if (part > 255) return -1;
		result = result << 8 | part;
		s = end;
		if (isspace((unsigned char)*s))
			while (isspace((unsigned char)*s)) s++;
		if (!*s) return result;
		if (isspace((unsigned char)s[-1])) return -1;
		if (*s++ != '.') return -1;
	}
	return -1;
}
