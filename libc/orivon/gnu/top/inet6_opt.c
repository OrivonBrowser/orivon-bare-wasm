// The options of an IPv6 extension header and its routing header, as RFC 3542 has them built and read (sections 7 and 10).
#include <netinet/in.h>
#include <netinet/ip6.h>
#include <stddef.h>
#include <string.h>

enum { PAD1 = 0, PADN = 1, HEADER = 2 };

static void pad(unsigned char *at, int count)
{
	if (!at || !count) return;
	memset(at, 0, count);
	if (count > 1) at[0] = PADN, at[1] = count - 2;
}

int inet6_opt_init(void *buffer, socklen_t size)
{
	if (buffer) {
		if (!size || size % 8) return -1;
		((unsigned char *)buffer)[1] = size / 8 - 1;
	}
	return HEADER;
}

int inet6_opt_append(void *buffer, socklen_t size, int offset, uint8_t type, socklen_t length, uint8_t align, void **data)
{
	if (offset < HEADER || type == PAD1 || type == PADN || length > 255 || !align || align > 8 || align & (align - 1) || align > length) return -1;
	int before = -(unsigned)(offset + 2) & (align - 1), whole = offset + before + 2 + length;
	if (!buffer) return whole;
	if ((socklen_t)whole > size) return -1;
	unsigned char *at = (unsigned char *)buffer + offset;
	pad(at, before);
	at += before;
	at[0] = type;
	at[1] = length;
	*data = at + 2;
	return whole;
}

int inet6_opt_finish(void *buffer, socklen_t size, int offset)
{
	if (offset < HEADER) return -1;
	int whole = (offset + 7) & ~7;
	if (buffer) {
		if ((socklen_t)whole > size) return -1;
		pad((unsigned char *)buffer + offset, whole - offset);
	}
	return whole;
}

int inet6_opt_set_val(void *data, int offset, void *value, socklen_t length)
{
	memcpy((char *)data + offset, value, length);
	return offset + length;
}

int inet6_opt_get_val(void *data, int offset, void *value, socklen_t length)
{
	memcpy(value, (char *)data + offset, length);
	return offset + length;
}

/* The next option after `offset`, padding passed over; `wanted` is one type, or -1 for any. */
static int following(void *buffer, socklen_t size, int offset, int wanted, uint8_t *type, socklen_t *length, void **data)
{
	unsigned char *all = buffer;
	if (offset == 0) offset = HEADER;
	else if (offset < HEADER) return -1;
	while (offset < size) {
		if (all[offset] == PAD1) {
			offset++;
			continue;
		}
		if (offset + 1 >= size || offset + 2 + all[offset+1] > size) return -1;
		int next = offset + 2 + all[offset+1];
		if (wanted < 0 ? all[offset] != PADN : all[offset] == wanted) {
			if (type) *type = all[offset];
			*length = all[offset+1];
			*data = all + offset + 2;
			return next;
		}
		offset = next;
	}
	return -1;
}

int inet6_opt_next(void *buffer, socklen_t size, int offset, uint8_t *type, socklen_t *length, void **data)
{
	return following(buffer, size, offset, -1, type, length, data);
}

int inet6_opt_find(void *buffer, socklen_t size, int offset, uint8_t type, socklen_t *length, void **data)
{
	if (type == PAD1) {
		if (offset == 0) offset = HEADER;
		else if (offset < HEADER) return -1;
		for (unsigned char *all = buffer; offset < size;) {
			if (all[offset] == PAD1) {
				*length = 0;
				*data = all + offset;
				return offset + 1;
			}
			if (offset + 1 >= size || (offset += 2 + all[offset+1]) > size) return -1;
		}
		return -1;
	}
	return following(buffer, size, offset, type, 0, length, data);
}

socklen_t inet6_rth_space(int type, int segments)
{
	return type == IPV6_RTHDR_TYPE_0 && segments >= 0 && segments <= 127 ? sizeof(struct ip6_rthdr0) + segments * sizeof(struct in6_addr) : 0;
}

void *inet6_rth_init(void *buffer, socklen_t size, int type, int segments)
{
	socklen_t whole = inet6_rth_space(type, segments);
	if (!whole || size < whole) return 0;
	struct ip6_rthdr *header = memset(buffer, 0, whole);
	header->ip6r_len = segments * sizeof(struct in6_addr) / 8;
	header->ip6r_type = type;
	return buffer;
}

static struct in6_addr *places(const void *buffer) { return (void *)((char *)buffer + sizeof(struct ip6_rthdr0)); }

int inet6_rth_add(void *buffer, const struct in6_addr *address)
{
	struct ip6_rthdr *header = buffer;
	if (header->ip6r_type != IPV6_RTHDR_TYPE_0 || header->ip6r_len * 8 / sizeof *address < header->ip6r_segleft + 1) return -1;
	memcpy(&places(buffer)[header->ip6r_segleft++], address, sizeof *address);
	return 0;
}

int inet6_rth_segments(const void *buffer)
{
	const struct ip6_rthdr *header = buffer;
	return header->ip6r_type == IPV6_RTHDR_TYPE_0 ? header->ip6r_len * 8 / (int)sizeof(struct in6_addr) : -1;
}

struct in6_addr *inet6_rth_getaddr(const void *buffer, int index)
{
	return index >= 0 && index < inet6_rth_segments(buffer) ? &places(buffer)[index] : 0;
}

int inet6_rth_reverse(const void *from, void *to)
{
	int count = inet6_rth_segments(from);
	if (count < 0) return -1;
	memmove(to, from, sizeof(struct ip6_rthdr0));
	for (int i = 0; i <= (count - 1) / 2 && count; i++) {
		struct in6_addr one = places(from)[i], other = places(from)[count-1-i];
		places(to)[i] = other;
		places(to)[count-1-i] = one;
	}
	((struct ip6_rthdr *)to)->ip6r_segleft = count;
	return 0;
}
