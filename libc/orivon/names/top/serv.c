// The services one after another: /etc/services, or the list built into the library where there is no file.
#include <netdb.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <netinet/in.h>
#include "../network/services.h"

#define ALIASES 8

static FILE *file;
static services_entry_t *entry;
static int index_in_entry, opened;
static struct servent one;
static char line[512], *aliases[ALIASES + 1];

static void rewind_list(void)
{
	if (file) rewind(file);
	else {
		file = fopen("/etc/services", "rbe");
		if (!file) init_services();
	}
	entry = services;
	index_in_entry = 0;
	opened = 1;
}

void setservent(int stayopen)
{
	rewind_list();
}

void endservent(void)
{
	if (file) fclose(file);
	file = 0;
	opened = 0;
}

static struct servent *from_file(void)
{
	while (fgets(line, sizeof line, file)) {
		char *save, *hash = strchr(line, '#');
		if (hash) *hash = 0;
		char *name = strtok_r(line, " \t\r\n", &save);
		char *port = name ? strtok_r(0, " \t\r\n", &save) : 0;
		char *slash = port ? strchr(port, '/') : 0;
		if (!slash) continue;
		*slash = 0;
		char *end;
		unsigned long number = strtoul(port, &end, 10);
		if (*end || number > 65535) continue;
		int n = 0;
		for (char *alias; n < ALIASES && (alias = strtok_r(0, " \t\r\n", &save)); n++) aliases[n] = alias;
		aliases[n] = 0;
		one = (struct servent){ .s_name = name, .s_aliases = aliases, .s_port = htons(number), .s_proto = slash + 1 };
		return &one;
	}
	return 0;
}

static struct servent *from_list(void)
{
	while (entry && index_in_entry >= entry->len_svcs) {
		entry = entry->hh.next;
		index_in_entry = 0;
	}
	if (!entry) return 0;
	struct service *s = &entry->svcs[index_in_entry++];
	aliases[0] = 0;
	one = (struct servent){ .s_name = entry->name, .s_aliases = aliases, .s_port = htons(s->port),
		.s_proto = s->proto == IPPROTO_UDP ? "udp" : "tcp" };
	return &one;
}

struct servent *getservent(void)
{
	if (!opened) rewind_list();
	return file ? from_file() : from_list();
}

static size_t length(const char *s)
{
	return strlen(s) + 1;
}

int getservbyport_r(int port, const char *proto, struct servent *out, char *buf, size_t size, struct servent **result)
{
	*result = 0;
	size_t align = -(uintptr_t)buf & (sizeof(char *) - 1);
	struct servent *found;
	rewind_list();
	while ((found = file ? from_file() : from_list()))
		if (found->s_port == port && (!proto || !strcmp(found->s_proto, proto))) break;
	int stored = 0;
	if (found) {
		int n = 0;
		while (found->s_aliases[n]) n++;
		size_t need = align + (n + 1) * sizeof(char *) + length(found->s_name) + length(found->s_proto);
		for (int i = 0; i < n; i++) need += length(found->s_aliases[i]);
		if (need > size) stored = ERANGE;
		else {
			char **list = (char **)(buf + align), *at = (char *)(list + n + 1);
			*out = *found;
			out->s_name = strcpy(at, found->s_name), at += length(at);
			out->s_proto = strcpy(at, found->s_proto), at += length(at);
			for (int i = 0; i < n; i++) list[i] = strcpy(at, found->s_aliases[i]), at += length(at);
			list[n] = 0;
			out->s_aliases = list;
			*result = out;
		}
	}
	endservent();
	return found ? stored : ENOENT;
}
