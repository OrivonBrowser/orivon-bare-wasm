// The hosts and the networks one after another, from /etc/hosts and /etc/networks. Where there is no hosts file, the one
// name every computer has: localhost.
#include <netdb.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

#define ALIASES 16

static FILE *hosts, *networks;
static char host_line[1024], *host_aliases[ALIASES + 1], *addresses[2];
static struct in_addr host_address;
static struct hostent host;
static char net_line[512], *net_aliases[ALIASES + 1];
static struct netent net;

static char *fields(char *line, char **save)
{
	char *hash = strchr(line, '#');
	if (hash) *hash = 0;
	return strtok_r(line, " \t\r\n", save);
}

static void rest(char **save, char **aliases)
{
	int n = 0;
	for (char *alias; n < ALIASES && (alias = strtok_r(0, " \t\r\n", save)); n++) aliases[n] = alias;
	aliases[n] = 0;
}

void sethostent(int stayopen)
{
	if (hosts) {
		rewind(hosts);
		return;
	}
	static const char own[] = "127.0.0.1 localhost\n";
	hosts = fopen("/etc/hosts", "rbe");
	if (!hosts) hosts = fmemopen((void *)own, sizeof own - 1, "r");
}

void endhostent(void)
{
	if (hosts) fclose(hosts);
	hosts = 0;
}

struct hostent *gethostent(void)
{
	if (!hosts) sethostent(0);
	while (hosts && fgets(host_line, sizeof host_line, hosts)) {
		char *save, *address = fields(host_line, &save);
		if (!address) continue;
		// Only IPv4 entries, and the loopback of IPv6 as IPv4's, which is what glibc lists.
		if (!strcmp(address, "::1")) host_address.s_addr = htonl(INADDR_LOOPBACK);
		else if (inet_pton(AF_INET, address, &host_address) != 1) continue;
		char *name = strtok_r(0, " \t\r\n", &save);
		if (!name) continue;
		rest(&save, host_aliases);
		addresses[0] = (char *)&host_address;
		addresses[1] = 0;
		host = (struct hostent){ .h_name = name, .h_aliases = host_aliases, .h_addrtype = AF_INET, .h_length = 4,
			.h_addr_list = addresses };
		return &host;
	}
	return 0;
}

void setnetent(int stayopen)
{
	if (networks) rewind(networks);
	else networks = fopen("/etc/networks", "rbe");
}

void endnetent(void)
{
	if (networks) fclose(networks);
	networks = 0;
}

struct netent *getnetent(void)
{
	if (!networks) setnetent(0);
	while (networks && fgets(net_line, sizeof net_line, networks)) {
		char *save, *name = fields(net_line, &save);
		char *number = name ? strtok_r(0, " \t\r\n", &save) : 0;
		if (!number) continue;
		// Fewer than four parts are the first parts of the number.
		int dots = 0;
		for (char *p = number; *p; p++) dots += *p == '.';
		char whole[64];
		snprintf(whole, sizeof whole, "%.40s%s", number, dots == 0 ? ".0.0.0" : dots == 1 ? ".0.0" : dots == 2 ? ".0" : "");
		in_addr_t value = inet_network(whole);
		if (value == (in_addr_t)-1) continue;
		rest(&save, net_aliases);
		net = (struct netent){ .n_name = name, .n_aliases = net_aliases, .n_addrtype = AF_INET, .n_net = value };
		return &net;
	}
	return 0;
}

struct netent *getnetbyname(const char *name)
{
	struct netent *n;
	setnetent(0);
	while ((n = getnetent())) {
		char **alias = n->n_aliases;
		if (!strcasecmp(n->n_name, name)) break;
		while (*alias && strcasecmp(*alias, name)) alias++;
		if (*alias) break;
	}
	endnetent();
	return n;
}

struct netent *getnetbyaddr(uint32_t number, int type)
{
	struct netent *n;
	setnetent(0);
	while ((n = getnetent()))
		if (n->n_addrtype == type && n->n_net == number) break;
	endnetent();
	return n;
}
