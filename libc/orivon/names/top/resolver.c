// The resolver. Addresses and names are asked of the host's own resolver, which knows every name its computer does, and
// the answer is written as the DNS message a program expects. Any other record is asked of the servers of
// /etc/resolv.conf, which names one where one answers; without it a name has no such record.
#include <resolv.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <string.h>
#include <errno.h>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include "../network/lookup.h"

#define ANSWERS 32
#define TTL 60

enum { TYPE_A = 1, TYPE_PTR = 12, TYPE_AAAA = 28 };

static int has_servers(void)
{
	char line[128], server[64];
	int before = errno, found = 0;
	FILE *f = fopen("/etc/resolv.conf", "rbe");
	while (f && !found && fgets(line, sizeof line, f))
		found = sscanf(line, "nameserver %63s", server) == 1;
	if (f) fclose(f);
	errno = before;
	return found;
}

static void put16(unsigned char *p, unsigned v)
{
	p[0] = v >> 8;
	p[1] = v;
}

struct reply {
	unsigned char bytes[2048];
	int length, answers;
};

static void add_record(struct reply *r, int type, const void *data, int length)
{
	if (r->length + 12 + length > (int)sizeof r->bytes) return;
	unsigned char *p = r->bytes + r->length;
	put16(p, 0xc00c);
	put16(p + 2, type);
	put16(p + 4, 1);
	put16(p + 6, 0);
	put16(p + 8, TTL);
	put16(p + 10, length);
	memcpy(p + 12, data, length);
	r->length += 12 + length;
	r->answers++;
}

static int addresses(struct reply *r, const char *name, int type)
{
	struct addrinfo hints = { .ai_family = type == TYPE_A ? AF_INET : AF_INET6, .ai_socktype = SOCK_STREAM }, *list, *a;
	int e = getaddrinfo(name, 0, &hints, &list);
	if (!e) {
		for (a = list; a; a = a->ai_next) {
			if (type == TYPE_A) add_record(r, type, &((struct sockaddr_in *)a->ai_addr)->sin_addr, 4);
			else add_record(r, type, &((struct sockaddr_in6 *)a->ai_addr)->sin6_addr, 16);
		}
		freeaddrinfo(list);
		return ns_r_noerror;
	}
	if (e == EAI_AGAIN) return ns_r_servfail;
	// A name with addresses of the other family exists, and has no record of this one.
	hints.ai_family = AF_UNSPEC;
	if (getaddrinfo(name, 0, &hints, &list)) return ns_r_nxdomain;
	freeaddrinfo(list);
	return ns_r_noerror;
}

static int reversed_address(const char *name, struct sockaddr_storage *out, socklen_t *length)
{
	size_t n = strlen(name);
	if (n > 13 && !strcasecmp(name + n - 13, ".in-addr.arpa")) {
		unsigned a, b, c, d;
		if (sscanf(name, "%u.%u.%u.%u.", &d, &c, &b, &a) != 4 || a > 255 || b > 255 || c > 255 || d > 255) return 0;
		struct sockaddr_in *in = (void *)out;
		*in = (struct sockaddr_in){ .sin_family = AF_INET, .sin_addr.s_addr = htonl(a << 24 | b << 16 | c << 8 | d) };
		*length = sizeof *in;
		return 1;
	}
	if (n == 72 && !strcasecmp(name + 63, ".ip6.arpa")) {
		struct sockaddr_in6 *in = (void *)out;
		*in = (struct sockaddr_in6){ .sin6_family = AF_INET6 };
		for (int i = 0; i < 32; i++) {
			char digit[2] = { name[2 * i], 0 };
			in->sin6_addr.s6_addr[15 - i / 2] |= strtoul(digit, 0, 16) << (i % 2 ? 4 : 0);
		}
		*length = sizeof *in;
		return 1;
	}
	return 0;
}

static int pointer(struct reply *r, const char *name)
{
	struct sockaddr_storage address;
	socklen_t length;
	char host[256];
	unsigned char encoded[256];
	if (!reversed_address(name, &address, &length)) return ns_r_nxdomain;
	if (getnameinfo((void *)&address, length, host, sizeof host, 0, 0, NI_NAMEREQD)) return ns_r_nxdomain;
	int n = dn_comp(host, encoded, sizeof encoded, 0, 0);
	if (n < 0) return ns_r_nxdomain;
	add_record(r, TYPE_PTR, encoded, n);
	return ns_r_noerror;
}

// An answer marked truncated is asked for again over TCP, where the whole of it fits.
static int over_tcp(const unsigned char *query, int length, unsigned char *answer, int size)
{
	struct resolvconf conf;
	char search[256];
	if (__get_resolv_conf(&conf, search, sizeof search) < 0) return -1;
	struct sockaddr_in to = { .sin_family = AF_INET, .sin_port = htons(53) };
	unsigned i = 0;
	while (i < conf.nns && conf.ns[i].family != AF_INET) i++;
	if (i == conf.nns) return -1;
	memcpy(&to.sin_addr, conf.ns[i].addr, 4);
	int fd = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0), got = -1;
	if (fd < 0) return -1;
	struct timeval wait = { .tv_sec = conf.timeout };
	setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &wait, sizeof wait);
	unsigned char head[2] = { length >> 8, length };
	if (!connect(fd, (void *)&to, sizeof to) && send(fd, head, 2, MSG_NOSIGNAL) == 2 &&
	    send(fd, query, length, MSG_NOSIGNAL) == length && recv(fd, head, 2, MSG_WAITALL) == 2) {
		int whole = head[0] << 8 | head[1], kept = whole > size ? size : whole;
		if (recv(fd, answer, kept, MSG_WAITALL) == kept) got = kept;
	}
	close(fd);
	return got;
}

int res_send(const unsigned char *query, int length, unsigned char *answer, int size)
{
	char name[256];
	int n;
	if (length < 17 || size < 12 || (n = dn_expand(query, query + length, query + 12, name, sizeof name)) < 0 ||
	    12 + n + 4 > length) {
		errno = EINVAL;
		return -1;
	}
	const unsigned char *q = query + 12 + n;
	int type = q[0] << 8 | q[1], class = q[2] << 8 | q[3];
	// An address is the host resolver's; a reverse name is a server's where there is one.
	int local = class == 1 && (type == TYPE_A || type == TYPE_AAAA || (type == TYPE_PTR && !has_servers()));
	if (!local && has_servers()) {
		int got = 0;
		if (__res_msend(1, &query, &length, &answer, &got, size) < 0 || !got) {
			errno = ETIMEDOUT;
			return -1;
		}
		if (got > 12 && answer[2] & 2) {
			int whole = over_tcp(query, length, answer, size);
			if (whole > 0) return whole;
		}
		return got > size ? size : got;
	}
	struct reply r = { .length = 12 + n + 4 };
	if (r.length > (int)sizeof r.bytes) return -1;
	memcpy(r.bytes, query, r.length);
	int code = ns_r_noerror;
	// A name in a query is complete: the dot keeps a search domain of the network out of it.
	char absolute[sizeof name + 1];
	snprintf(absolute, sizeof absolute, "%s%s", name, *name ? "." : "");
	if (local) code = type == TYPE_PTR ? pointer(&r, name) : addresses(&r, absolute, type);
	r.bytes[2] = 0x81;
	r.bytes[3] = 0x80 | code;
	put16(r.bytes + 4, 1);
	put16(r.bytes + 6, r.answers);
	put16(r.bytes + 8, 0);
	put16(r.bytes + 10, 0);
	if (r.length > size) {
		r.bytes[2] |= 2;
		r.length = size;
	}
	memcpy(answer, r.bytes, r.length);
	return r.length;
}

int res_query(const char *name, int class, int type, unsigned char *answer, int size)
{
	unsigned char query[280];
	// res_mkquery takes a type of one byte; CAA's and the like have two.
	int length = res_mkquery(0, name, class, type > 255 ? 1 : type, 0, 0, 0, query, sizeof query);
	if (length >= 16 && type > 255) {
		query[length - 4] = type >> 8;
		query[length - 3] = type;
	}
	if (length < 0) {
		h_errno = NO_RECOVERY;
		return -1;
	}
	int got = res_send(query, length, answer, size);
	if (got < 12) {
		h_errno = TRY_AGAIN;
		return -1;
	}
	int code = answer[3] & 15;
	if (!code && (answer[6] || answer[7])) return got;
	h_errno = code == ns_r_nxdomain ? HOST_NOT_FOUND : code == ns_r_servfail ? TRY_AGAIN : code ? NO_RECOVERY : NO_DATA;
	return -1;
}

// The name in each domain of resolv.conf's search list, and by itself: first when it has a dot, last when it has none.
int res_search(const char *name, int class, int type, unsigned char *answer, int size)
{
	struct resolvconf conf;
	char search[256];
	size_t length = strlen(name);
	if (!has_servers() || (length && name[length - 1] == '.') || __get_resolv_conf(&conf, search, sizeof search) < 0)
		return res_query(name, class, type, answer, size);
	int dots = 0, got;
	for (const char *p = name; *p; p++) dots += *p == '.';
	if (dots >= (int)conf.ndots && (got = res_query(name, class, type, answer, size)) >= 0) return got;
	char *save;
	for (char *domain = strtok_r(search, " \t\r\n", &save); domain; domain = strtok_r(0, " \t\r\n", &save))
		if ((got = res_querydomain(name, domain, class, type, answer, size)) >= 0) return got;
	return dots >= (int)conf.ndots ? -1 : res_query(name, class, type, answer, size);
}

int res_ninit(res_state state)
{
	struct resolvconf conf;
	memset(state, 0, sizeof *state);
	state->retrans = RES_TIMEOUT;
	state->retry = RES_DFLRETRY;
	state->options = RES_INIT | RES_DEFAULT;
	state->ndots = 1;
	if (__get_resolv_conf(&conf, state->defdname, sizeof state->defdname) < 0) return -1;
	// As glibc: the search list's domains one by one, the first of them the default domain.
	char *save, *domain = strtok_r(state->defdname, " \t\r\n", &save);
	for (int i = 0; domain && i < MAXDNSRCH; i++, domain = strtok_r(0, " \t\r\n", &save))
		state->dnsrch[i] = domain;
	state->retrans = conf.timeout;
	state->retry = conf.attempts;
	state->ndots = conf.ndots;
	for (unsigned i = 0; i < conf.nns && state->nscount < MAXNS; i++) {
		if (conf.ns[i].family != AF_INET) continue;
		struct sockaddr_in *to = &state->nsaddr_list[state->nscount++];
		*to = (struct sockaddr_in){ .sin_family = AF_INET, .sin_port = htons(53) };
		memcpy(&to->sin_addr, conf.ns[i].addr, 4);
	}
	return 0;
}

int res_init(void)
{
	return res_ninit(&_res);
}

void res_nclose(res_state state)
{
}

void res_close(void)
{
}

int res_nquery(res_state state, const char *name, int class, int type, unsigned char *answer, int size)
{
	return res_query(name, class, type, answer, size);
}

int res_nsearch(res_state state, const char *name, int class, int type, unsigned char *answer, int size)
{
	return res_search(name, class, type, answer, size);
}

int res_nquerydomain(res_state state, const char *name, const char *domain, int class, int type, unsigned char *answer, int size)
{
	return res_querydomain(name, domain, class, type, answer, size);
}

int res_nmkquery(res_state state, int op, const char *name, int class, int type, const unsigned char *data, int length,
		const unsigned char *record, unsigned char *out, int size)
{
	return res_mkquery(op, name, class, type, data, length, record, out, size);
}

int res_nsend(res_state state, const unsigned char *query, int length, unsigned char *answer, int size)
{
	return res_send(query, length, answer, size);
}
