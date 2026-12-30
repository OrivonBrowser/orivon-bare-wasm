// Lays an entry of a table of names into the memory a caller gave: the lists of pointers first, then the texts.
#ifndef ORIVON_PACK_H
#define ORIVON_PACK_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>

struct pack { char *at, *end; int full; };

static inline struct pack __pack(char *buffer, size_t size)
{
	size_t skip = -(uintptr_t)buffer & (sizeof(char *) - 1);
	return (struct pack){ buffer + (skip < size ? skip : size), buffer + size, 0 };
}

static inline void *__pack_bytes(struct pack *p, const void *from, size_t size)
{
	if ((size_t)(p->end - p->at) < size) {
		p->full = 1;
		return 0;
	}
	void *to = memcpy(p->at, from, size);
	p->at += size;
	return to;
}

static inline char *__pack_text(struct pack *p, const char *from)
{
	return __pack_bytes(p, from, strlen(from) + 1);
}

// The list as it is; __pack_texts then copies what it points to.
static inline char **__pack_list(struct pack *p, char *const *from)
{
	size_t n = 0;
	while (from[n]) n++;
	return __pack_bytes(p, from, (n + 1) * sizeof *from);
}

static inline void __pack_texts(struct pack *p, char **list)
{
	for (; !p->full && *list; list++) *list = __pack_text(p, *list);
}
#endif
