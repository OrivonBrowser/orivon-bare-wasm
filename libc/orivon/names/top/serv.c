// The services one after another: /etc/services, or the list built into the library where there is no file.
#define _GNU_SOURCE
#include <netdb.h>
#include <pthread.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <netinet/in.h>
#include "../network/services.h"
#include "orivon_pack.h"

#define ALIASES 8

// Where a walk has got to. getservent has one of its own; a lookup by port takes one on its stack, so threads do not share it.
struct walk {
	FILE *file;
	services_entry_t *entry;
	int index_in_entry, opened;
	struct servent one;
	char line[512], *aliases[ALIASES + 1];
};
static struct walk walker;

static void rewind_list(struct walk *w)
{
	if (w->file) rewind(w->file);
	else {
		w->file = fopen("/etc/services", "rbe");
		if (!w->file) init_services();
	}
	w->entry = services;
	w->index_in_entry = 0;
	w->opened = 1;
}

void setservent(int stayopen)
{
	rewind_list(&walker);
}

static void close_list(struct walk *w)
{
	if (w->file) fclose(w->file);
	w->file = 0;
	w->opened = 0;
}

void endservent(void)
{
	close_list(&walker);
}

static struct servent *from_file(struct walk *w)
{
	char *line = w->line, **aliases = w->aliases;
	while (fgets(line, sizeof w->line, w->file)) {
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
		w->one = (struct servent){ .s_name = name, .s_aliases = aliases, .s_port = htons(number), .s_proto = slash + 1 };
		return &w->one;
	}
	return 0;
}

static struct servent *from_list(struct walk *w)
{
	while (w->entry && w->index_in_entry >= w->entry->len_svcs) {
		w->entry = w->entry->hh.next;
		w->index_in_entry = 0;
	}
	if (!w->entry) return 0;
	struct service *s = &w->entry->svcs[w->index_in_entry++];
	w->aliases[0] = 0;
	w->one = (struct servent){ .s_name = w->entry->name, .s_aliases = w->aliases, .s_port = htons(s->port),
		.s_proto = s->proto == IPPROTO_UDP ? "udp" : "tcp" };
	return &w->one;
}

struct servent *getservent(void)
{
	if (!walker.opened) rewind_list(&walker);
	return walker.file ? from_file(&walker) : from_list(&walker);
}

static int store(const struct servent *found, struct servent *out, char *buf, size_t size, struct servent **result)
{
	struct pack p = __pack(buf, size);
	struct servent copy = *found;
	copy.s_aliases = __pack_list(&p, found->s_aliases);
	copy.s_name = __pack_text(&p, found->s_name);
	copy.s_proto = __pack_text(&p, found->s_proto);
	if (!p.full) __pack_texts(&p, copy.s_aliases);
	if (p.full) return ERANGE;
	*out = copy;
	*result = out;
	return 0;
}

// An entry the buffer has no room for is given again to the next call, as glibc does.
int getservent_r(struct servent *out, char *buf, size_t size, struct servent **result)
{
	static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
	*result = 0;
	pthread_mutex_lock(&lock);
	if (!walker.opened) rewind_list(&walker);
	off_t place = walker.file ? ftello(walker.file) : 0;
	services_entry_t *entry = walker.entry;
	int index = walker.index_in_entry;
	struct servent *found = getservent();
	int error = found ? store(found, out, buf, size, result) : ENOENT;
	if (error == ERANGE) {
		if (walker.file) fseeko(walker.file, place, SEEK_SET);
		walker.entry = entry;
		walker.index_in_entry = index;
	}
	pthread_mutex_unlock(&lock);
	return error;
}

// The first entry that has this port, or where a name is given this name or alias, of this protocol; copied to the caller's buffer.
static int find(const char *name, int port, const char *proto, struct servent *out, char *buf, size_t size,
	struct servent **result)
{
	*result = 0;
	struct servent *found;
	struct walk w;
	w.file = 0;
	rewind_list(&w);
	while ((found = w.file ? from_file(&w) : from_list(&w))) {
		if (proto && strcmp(found->s_proto, proto)) continue;
		if (!name) {
			if (found->s_port == port) break;
			continue;
		}
		char **alias = found->s_aliases;
		if (!strcmp(found->s_name, name)) break;
		while (*alias && strcmp(*alias, name)) alias++;
		if (*alias) break;
	}
	// As glibc: nothing found is no error, only no result.
	int stored = found ? store(found, out, buf, size, result) : 0;
	close_list(&w);
	return stored;
}

int getservbyport_r(int port, const char *proto, struct servent *out, char *buf, size_t size, struct servent **result)
{
	return find(0, port, proto, out, buf, size, result);
}

int getservbyname_r(const char *name, const char *proto, struct servent *out, char *buf, size_t size,
	struct servent **result)
{
	return find(name, 0, proto, out, buf, size, result);
}

struct servent *getservbyname(const char *name, const char *proto)
{
	static struct servent one;
	static char buf[512];
	struct servent *result;
	return getservbyname_r(name, proto, &one, buf, sizeof buf, &result) ? 0 : result;
}
