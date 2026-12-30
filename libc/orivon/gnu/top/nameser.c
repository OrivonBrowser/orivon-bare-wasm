// Domain names between their text and their wire form, times to live, networks and base 64, as glibc's libresolv has them.
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <arpa/nameser.h>
#include <ctype.h>
#include <errno.h>
#include <resolv.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

enum { POINTER = 0xc0, LONGEST = 255 };

static int fail(int error)
{
	errno = error;
	return -1;
}

static int is_digit(int c)
{
	return c >= '0' && c <= '9';
}

int ns_name_ntop(const unsigned char *name, char *text, size_t size)
{
	char *at = text, *end = text + size;
	unsigned length;
	while ((length = *name++)) {
		if (length & POINTER) return fail(EMSGSIZE);
		if (at != text) {
			if (at >= end) return fail(EMSGSIZE);
			*at++ = '.';
		}
		if (at + length >= end) return fail(EMSGSIZE);
		for (; length; length--) {
			unsigned c = *name++;
			if (strchr("\".;\\()@$", c) && c) {
				if (at + 1 >= end) return fail(EMSGSIZE);
				*at++ = '\\';
				*at++ = c;
			} else if (c <= 0x20 || c >= 0x7f) {
				if (at + 3 >= end) return fail(EMSGSIZE);
				*at++ = '\\';
				*at++ = '0' + c / 100;
				*at++ = '0' + c / 10 % 10;
				*at++ = '0' + c % 10;
			} else {
				if (at >= end) return fail(EMSGSIZE);
				*at++ = c;
			}
		}
	}
	if (at == text) {
		if (at >= end) return fail(EMSGSIZE);
		*at++ = '.';
	}
	if (at >= end) return fail(EMSGSIZE);
	*at++ = 0;
	return at - text;
}

// 1 for a name that ends with its dot, 0 for one that does not.
int ns_name_pton(const char *text, unsigned char *name, size_t size)
{
	unsigned char *at = name, *end = name + size, *label = at++;
	int c, whole = 0;
	while ((c = (unsigned char)*text++)) {
		if (c == '\\') {
			if (!(c = (unsigned char)*text++)) return fail(EMSGSIZE);
			if (is_digit(c)) {
				if (!is_digit(text[0]) || !is_digit(text[1])) return fail(EMSGSIZE);
				c = (c - '0') * 100 + (text[0] - '0') * 10 + text[1] - '0';
				text += 2;
				if (c > 255) return fail(EMSGSIZE);
			}
		} else if (c == '.') {
			int length = at - label - 1;
			if (length & POINTER || label >= end) return fail(EMSGSIZE);
			*label = length;
			if (!*text) {
				whole = 1;
				break;
			}
			if (!length || *text == '.') return fail(EMSGSIZE);
			label = at++;
			continue;
		}
		if (at >= end) return fail(EMSGSIZE);
		*at++ = c;
	}
	int length = at - label - 1;
	if (length & POINTER || label >= end) return fail(EMSGSIZE);
	*label = length;
	if (length) {
		if (at >= end) return fail(EMSGSIZE);
		*at++ = 0;
	}
	return at - name > LONGEST ? fail(EMSGSIZE) : whole;
}

int ns_name_ntol(const unsigned char *name, unsigned char *lower, size_t size)
{
	unsigned char *at = lower, *end = lower + size;
	unsigned length;
	if (at >= end) return fail(EMSGSIZE);
	while ((length = *name++)) {
		if (length & POINTER) return fail(EMSGSIZE);
		*at++ = length;
		if (at + length >= end) return fail(EMSGSIZE);
		for (; length; length--, name++) *at++ = *name >= 'A' && *name <= 'Z' ? *name + 32 : *name;
	}
	*at++ = 0;
	return at - lower;
}

int ns_name_unpack(const unsigned char *message, const unsigned char *end, const unsigned char *name, unsigned char *to, size_t size)
{
	const unsigned char *from = name;
	unsigned char *at = to, *limit = to + size;
	int taken = -1, seen = 0;
	unsigned length;
	if (from < message || from >= end) return fail(EMSGSIZE);
	while ((length = *from++)) {
		if (!(length & POINTER)) {
			if (at + length + 1 >= limit || from + length >= end) return fail(EMSGSIZE);
			seen += length + 1;
			*at++ = length;
			memcpy(at, from, length);
			at += length;
			from += length;
		} else if ((length & POINTER) == POINTER) {
			if (from >= end) return fail(EMSGSIZE);
			if (taken < 0) taken = from - name + 1;
			unsigned place = (length & 0x3f) << 8 | *from;
			if (place >= (size_t)(end - message)) return fail(EMSGSIZE);
			from = message + place;
			// More seen than the message holds is a pointer that goes round.
			seen += 2;
			if (seen >= end - message) return fail(EMSGSIZE);
		} else return fail(EMSGSIZE);
	}
	if (at >= limit) return fail(EMSGSIZE);
	*at = 0;
	return taken < 0 ? from - name : taken;
}

static int lower(int c)
{
	return c >= 'A' && c <= 'Z' ? c + 32 : c;
}

// Where in the message this name, or the rest of one, is already written.
static int written(const unsigned char *name, const unsigned char *message, const unsigned char **names, const unsigned char **last)
{
	for (; names < last; names++) {
		for (const unsigned char *start = *names; *start && !(*start & POINTER) && start - message < 0x4000; start += *start + 1) {
			const unsigned char *a = name, *b = start;
			unsigned n;
			while ((n = *b++)) {
				if ((n & POINTER) == POINTER) {
					b = message + ((n & 0x3f) << 8 | *b);
					continue;
				}
				if (n & POINTER) return fail(EMSGSIZE);
				if (n != *a++) goto next;
				for (; n; n--) if (lower(*a++) != lower(*b++)) goto next;
				if (!*a && !*b) return start - message;
				if (!*a) goto next;
			}
next:;
		}
	}
	return fail(ENOENT);
}

int ns_name_pack(const unsigned char *name, unsigned char *to, int size, const unsigned char **names, const unsigned char **last)
{
	const unsigned char *message = 0, **known = 0, **next = 0, *from = name;
	unsigned char *at = to, *end = to + size;
	int length = 0, first = 1;
	unsigned n;
	if (names && (message = *names++)) {
		for (next = names; *next; next++);
		known = next;
	}
	do {
		n = *from;
		if (n & POINTER) return fail(EMSGSIZE);
		length += n + 1;
		if (length > LONGEST) return fail(EMSGSIZE);
		from += n + 1;
	} while (n);
	from = name;
	do {
		n = *from;
		if (n && message) {
			int place = written(from, message, names, known);
			if (place >= 0) {
				if (end - at <= 1) goto full;
				*at++ = place >> 8 | POINTER;
				*at++ = place;
				return at - to;
			}
			if (last && next < last - 1 && at - message < 0x4000 && first) {
				*next++ = at;
				*next = 0;
				first = 0;
			}
		}
		if (n + 1 > (size_t)(end - at)) goto full;
		memcpy(at, from, n + 1);
		from += n + 1;
		at += n + 1;
	} while (n);
	return at - to;
full:
	if (message) *known = 0;
	return fail(EMSGSIZE);
}

int ns_name_compress(const char *text, unsigned char *to, size_t size, const unsigned char **names, const unsigned char **last)
{
	unsigned char name[LONGEST];
	return ns_name_pton(text, name, sizeof name) < 0 ? -1 : ns_name_pack(name, to, size, names, last);
}

int ns_name_skip(const unsigned char **place, const unsigned char *end)
{
	const unsigned char *at = *place;
	while (at < end) {
		unsigned n = *at++;
		if ((n & POINTER) == POINTER ? at >= end : n & POINTER || n > (size_t)(end - at)) break;
		at += (n & POINTER) == POINTER ? 1 : n;
		if (n && !(n & POINTER)) continue;
		*place = at;
		return 0;
	}
	return fail(EMSGSIZE);
}

void ns_name_rollback(const unsigned char *from, const unsigned char **names, const unsigned char **last)
{
	for (; names < last && *names; names++) {
		if (*names < from) continue;
		*names = 0;
		break;
	}
}

// Whether the character before text[at] is a backslash that is not itself escaped.
static int escaped(const char *text, size_t at)
{
	int is = 0;
	while (at-- > 0 && text[at] == '\\') is = !is;
	return is;
}

int ns_makecanon(const char *text, char *to, size_t size)
{
	size_t n = strlen(text);
	if (n + 2 > size) return fail(EMSGSIZE);
	memcpy(to, text, n + 1);
	while (n && to[n - 1] == '.') {
		if (n >= 2 && to[n - 2] == '\\' && (n < 3 || to[n - 3] != '\\')) break;
		to[--n] = 0;
	}
	to[n++] = '.';
	to[n] = 0;
	return 0;
}

int ns_samename(const char *a, const char *b)
{
	char one[NS_MAXDNAME], other[NS_MAXDNAME];
	if (ns_makecanon(a, one, sizeof one) < 0 || ns_makecanon(b, other, sizeof other) < 0) return -1;
	return !strcasecmp(one, other);
}

int ns_samedomain(const char *a, const char *b)
{
	size_t n = strlen(a), m = strlen(b);
	if (n && a[n - 1] == '.' && !escaped(a, n - 1)) n--;
	if (m && b[m - 1] == '.' && !escaped(b, m - 1)) m--;
	if (!m) return 1;
	if (m > n) return 0;
	if (m == n) return !strncasecmp(a, b, m);
	size_t more = n - m;
	return more >= 2 && a[more - 1] == '.' && !escaped(a, more - 1) && !strncasecmp(a + more, b, m);
}

int ns_subdomain(const char *a, const char *b)
{
	return ns_samename(a, b) != 1 && ns_samedomain(a, b);
}

int ns_format_ttl(unsigned long seconds, char *text, size_t size)
{
	static const struct { char unit; unsigned long is; } units[] = { { 'W', 604800 }, { 'D', 86400 }, { 'H', 3600 }, { 'M', 60 }, { 'S', 1 } };
	char *at = text;
	int written = 0;
	for (int i = 0; i < 5; i++) {
		unsigned long n = seconds / units[i].is;
		seconds %= units[i].is;
		if (!n && !(i == 4 && !written)) continue;
		char one[32];
		size_t length = snprintf(one, sizeof one, "%lu%c", n, units[i].unit);
		if (length + 1 > size) return -1;
		strcpy(at, one);
		at += length;
		size -= length;
		written++;
	}
	if (written > 1) for (char *p = text; *p; p++) *p = lower(*p);
	return at - text;
}

int ns_parse_ttl(const char *text, unsigned long *seconds)
{
	unsigned long all = 0, one = 0;
	int digits = 0, units = 0, c;
	while ((c = (unsigned char)*text++)) {
		if (is_digit(c)) {
			one = one * 10 + (c - '0');
			digits++;
			continue;
		}
		if (!digits) return fail(EINVAL);
		switch (lower(c)) {
		case 'w': one *= 7; /* fall through */
		case 'd': one *= 24; /* fall through */
		case 'h': one *= 60; /* fall through */
		case 'm': one *= 60; /* fall through */
		case 's': break;
		default: return fail(EINVAL);
		}
		all += one;
		one = 0;
		digits = 0;
		units = 1;
	}
	if (digits) {
		if (units) return fail(EINVAL);
		all += one;
	} else if (!units) return fail(EINVAL);
	*seconds = all;
	return 0;
}

// The name in wire form, where its text is all of characters that can be seen.
static int read_name(const char *text, unsigned char name[LONGEST])
{
	for (const char *p = text; *p; p++) if (*p <= ' ' || *p > '~') return 0;
	return ns_name_pton(text, name, LONGEST) >= 0;
}

// Letters, digits, - and _ in every label.
static int host(const unsigned char *name)
{
	for (unsigned n; (n = *name++);)
		for (; n; n--, name++)
			if (!is_digit(*name) && !(lower(*name) >= 'a' && lower(*name) <= 'z') && *name != '-' && *name != '_') return 0;
	return 1;
}

static int dash(const unsigned char *name)
{
	return name[0] && name[1] == '-';
}

int res_dnok(const char *text)
{
	unsigned char name[LONGEST];
	return read_name(text, name);
}

int res_hnok(const char *text)
{
	unsigned char name[LONGEST];
	return read_name(text, name) && !dash(name) && host(name);
}

int res_ownok(const char *text)
{
	unsigned char name[LONGEST];
	if (!read_name(text, name) || dash(name)) return 0;
	return host(name[0] == 1 && name[1] == '*' ? name + 2 : name);
}

// The mailbox before the first dot may be any text.
int res_mailok(const char *text)
{
	unsigned char name[LONGEST];
	if (!read_name(text, name)) return 0;
	return !name[0] || (name[name[0] + 1] && host(name + name[0] + 1));
}

static const char letters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

int __b64_ntop(const unsigned char *from, size_t length, char *text, size_t size)
{
	size_t n = (length + 2) / 3 * 4;
	if (n >= size) return -1;
	char *at = text;
	for (; length > 2; length -= 3, from += 3) {
		*at++ = letters[from[0] >> 2];
		*at++ = letters[(from[0] & 3) << 4 | from[1] >> 4];
		*at++ = letters[(from[1] & 15) << 2 | from[2] >> 6];
		*at++ = letters[from[2] & 63];
	}
	if (length) {
		unsigned second = length > 1 ? from[1] : 0;
		*at++ = letters[from[0] >> 2];
		*at++ = letters[(from[0] & 3) << 4 | second >> 4];
		*at++ = length > 1 ? letters[(second & 15) << 2] : '=';
		*at++ = '=';
	}
	*at = 0;
	return n;
}

static int blank(int c)
{
	return c == ' ' || (c >= '\t' && c <= '\r');
}

int __b64_pton(const char *text, unsigned char *to, size_t size)
{
	size_t at = 0;
	int state = 0, c;
	while ((c = (unsigned char)*text++)) {
		if (blank(c)) continue;
		if (c == '=') break;
		const char *letter = strchr(letters, c);
		if (!letter) return -1;
		unsigned v = letter - letters;
		if (to) {
			if (at + (state == 1 || state == 2) >= size) return -1;
			switch (state) {
			case 0: to[at] = v << 2; break;
			case 1: to[at] |= v >> 4; to[at + 1] = (v & 15) << 4; break;
			case 2: to[at] |= v >> 2; to[at + 1] = (v & 3) << 6; break;
			case 3: to[at] |= v; break;
			}
		}
		if (state) at++;
		state = (state + 1) % 4;
	}
	if (c != '=') return state ? -1 : (int)at;
	c = (unsigned char)*text++;
	if (state < 2) return -1;
	if (state == 2) {
		while (blank(c)) c = (unsigned char)*text++;
		if (c != '=') return -1;
		c = (unsigned char)*text++;
	}
	for (; c; c = (unsigned char)*text++) if (!blank(c)) return -1;
	// What is left of the last letter has to be nothing.
	return to && at < size && to[at] ? -1 : (int)at;
}

char *inet_net_ntop(int family, const void *address, int bits, char *text, size_t size)
{
	const unsigned char *from = address;
	char *at = text;
	if (family != AF_INET) {
		errno = EAFNOSUPPORT;
		return 0;
	}
	if (bits < 0 || bits > 32) {
		errno = EINVAL;
		return 0;
	}
	if (!bits) {
		if (size < sizeof "0") goto full;
		*at++ = '0';
		size--;
		*at = 0;
	}
	for (int left = bits / 8; left; left--) {
		if (size < sizeof "255.") goto full;
		int n = sprintf(at, left > 1 ? "%u." : "%u", *from++);
		at += n;
		size -= n;
	}
	if (bits % 8) {
		if (size < sizeof ".255") goto full;
		int n = sprintf(at, at == text ? "%u" : ".%u", *from & (0xff00 >> bits % 8 & 0xff));
		at += n;
		size -= n;
	}
	if (size < sizeof "/32") goto full;
	sprintf(at, "/%u", bits);
	return text;
full:
	errno = EMSGSIZE;
	return 0;
}

int inet_net_pton(int family, const char *text, void *address, size_t size)
{
	unsigned char *to = address, *at = to, *end = to + size;
	int c = (unsigned char)*text++, bits = -1;
	if (family != AF_INET) return fail(EAFNOSUPPORT);
	if (c == '0' && lower((unsigned char)text[0]) == 'x' && isxdigit((unsigned char)text[1])) {
		if (!size) return fail(EMSGSIZE);
		int half = 0, value = 0;
		text++;
		while ((c = (unsigned char)*text++) && isxdigit(c)) {
			value = value << 4 | (is_digit(c) ? c - '0' : lower(c) - 'a' + 10);
			if ((half = !half)) continue;
			if (at >= end) return fail(EMSGSIZE);
			*at++ = value;
		}
		if (half) {
			if (at >= end) return fail(EMSGSIZE);
			*at++ = value << 4;
		}
	} else if (is_digit(c)) {
		for (;;) {
			int value = 0;
			do {
				value = value * 10 + c - '0';
				if (value > 255) return fail(ENOENT);
			} while (is_digit(c = (unsigned char)*text++));
			if (at >= end) return fail(EMSGSIZE);
			*at++ = value;
			if (!c || c == '/') break;
			if (c != '.' || !is_digit(c = (unsigned char)*text++)) return fail(ENOENT);
		}
	} else return fail(ENOENT);
	if (c == '/' && is_digit((unsigned char)text[0]) && at > to) {
		bits = 0;
		while (is_digit(c = (unsigned char)*text++)) {
			if (bits <= 32) bits = bits * 10 + c - '0';
		}
		if (bits > 32) return fail(c ? ENOENT : EMSGSIZE);
	}
	if (c || at == to) return fail(ENOENT);
	if (bits < 0) {
		// The width its class says, or as many bytes as were written.
		bits = *to >= 240 ? 32 : *to >= 224 ? 4 : *to >= 192 ? 24 : *to >= 128 ? 16 : 8;
		if (bits >= 8 && bits < (at - to) * 8) bits = (at - to) * 8;
	}
	while (bits > (at - to) * 8) {
		if (at >= end) return fail(EMSGSIZE);
		*at++ = 0;
	}
	return bits;
}
