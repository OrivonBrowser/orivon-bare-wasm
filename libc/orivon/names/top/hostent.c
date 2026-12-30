// The hosts and the networks one after another, from /etc/hosts and /etc/networks. Where there is no hosts file, the one
// name every computer has: localhost.
#define _GNU_SOURCE
#include <netdb.h>
#include <errno.h>
#include <pthread.h>
#include "orivon_pack.h"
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
	// A walk under way keeps its place, as with glibc.
	FILE *walk = networks;
	networks = 0;
	setnetent(0);
	while ((n = getnetent())) {
		char **alias = n->n_aliases;
		if (!strcasecmp(n->n_name, name)) break;
		while (*alias && strcasecmp(*alias, name)) alias++;
		if (*alias) break;
	}
	endnetent();
	networks = walk;
	return n;
}

struct netent *getnetbyaddr(uint32_t number, int type)
{
	struct netent *n;
	// A walk under way keeps its place, as with glibc.
	FILE *walk = networks;
	networks = 0;
	setnetent(0);
	while ((n = getnetent()))
		if (n->n_addrtype == type && n->n_net == number) break;
	endnetent();
	networks = walk;
	return n;
}

// The other names of the first line of /etc/hosts that has this name and an address of this family: how many, or -1
// where no line has it. The aliases point into line.
int __orivon_host_aliases(const char *name, int family, char *line, size_t size, char **aliases, int max)
{
	FILE *f = fopen("/etc/hosts", "rbe");
	int found = -1;
	while (f && found < 0 && fgets(line, size, f)) {
		char *save, *address = fields(line, &save), *word;
		unsigned char bytes[16];
		if (!address || inet_pton(family, address, bytes) != 1) continue;
		char *first = strtok_r(0, " \t\r\n", &save);
		if (!first) continue;
		int n = 0, match = !strcasecmp(first, name);
		while (n < max && (word = strtok_r(0, " \t\r\n", &save))) {
			aliases[n++] = word;
			match |= !strcasecmp(word, name);
		}
		if (match) found = n;
	}
	if (f) fclose(f);
	return found;
}

static pthread_mutex_t walking = PTHREAD_MUTEX_INITIALIZER;

// Nothing left, nothing found and no room, each in both of the ways these calls say it.
static int answer(int error, int *h_errnop)
{
	*h_errnop = error == ERANGE ? NETDB_INTERNAL : error ? HOST_NOT_FOUND : NETDB_SUCCESS;
	return error;
}

static int store_net(const struct netent *found, struct netent *out, char *buffer, size_t size, struct netent **result)
{
	struct pack p = __pack(buffer, size);
	struct netent copy = *found;
	copy.n_aliases = __pack_list(&p, found->n_aliases);
	copy.n_name = __pack_text(&p, found->n_name);
	if (!p.full) __pack_texts(&p, copy.n_aliases);
	if (p.full) return ERANGE;
	*out = copy;
	*result = out;
	return 0;
}

// An entry the buffer has no room for is given again to the next call, as glibc does.
int gethostent_r(struct hostent *out, char *buffer, size_t size, struct hostent **result, int *h_errnop)
{
	*result = 0;
	pthread_mutex_lock(&walking);
	if (!hosts) sethostent(0);
	off_t place = hosts ? ftello(hosts) : 0;
	struct hostent *found = gethostent();
	int error = ENOENT;
	if (found) {
		struct pack p = __pack(buffer, size);
		struct hostent copy = *found;
		copy.h_aliases = __pack_list(&p, found->h_aliases);
		copy.h_addr_list = __pack_list(&p, found->h_addr_list);
		char *address = __pack_bytes(&p, found->h_addr_list[0], found->h_length);
		copy.h_name = __pack_text(&p, found->h_name);
		if (!p.full) __pack_texts(&p, copy.h_aliases);
		error = p.full ? ERANGE : 0;
		if (!error) {
			copy.h_addr_list[0] = address;
			*out = copy;
			*result = out;
		} else fseeko(hosts, place, SEEK_SET);
	}
	pthread_mutex_unlock(&walking);
	return answer(error, h_errnop);
}

int getnetent_r(struct netent *out, char *buffer, size_t size, struct netent **result, int *h_errnop)
{
	*result = 0;
	pthread_mutex_lock(&walking);
	if (!networks) setnetent(0);
	off_t place = networks ? ftello(networks) : 0;
	struct netent *found = getnetent();
	int error = found ? store_net(found, out, buffer, size, result) : ENOENT;
	if (error == ERANGE) fseeko(networks, place, SEEK_SET);
	pthread_mutex_unlock(&walking);
	return answer(error, h_errnop);
}

int getnetbyname_r(const char *name, struct netent *out, char *buffer, size_t size, struct netent **result, int *h_errnop)
{
	*result = 0;
	pthread_mutex_lock(&walking);
	struct netent *found = getnetbyname(name);
	int error = found ? store_net(found, out, buffer, size, result) : 0;
	pthread_mutex_unlock(&walking);
	answer(found ? error : ENOENT, h_errnop);
	return error;
}

int getnetbyaddr_r(uint32_t number, int type, struct netent *out, char *buffer, size_t size, struct netent **result, int *h_errnop)
{
	*result = 0;
	pthread_mutex_lock(&walking);
	struct netent *found = getnetbyaddr(number, type);
	int error = found ? store_net(found, out, buffer, size, result) : 0;
	pthread_mutex_unlock(&walking);
	answer(found ? error : ENOENT, h_errnop);
	return error;
}
