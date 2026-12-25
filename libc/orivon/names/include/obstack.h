// Stacks of objects, with the names GNU's obstack.h has. A program defines obstack_chunk_alloc and obstack_chunk_free.
#ifndef _OBSTACK_H
#define _OBSTACK_H

#include <stddef.h>
#include <stdarg.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

struct _obstack_chunk {
	char *limit;
	struct _obstack_chunk *prev;
	char contents[];
};

struct obstack {
	size_t chunk_size;
	struct _obstack_chunk *chunk;
	char *object_base, *next_free, *chunk_limit;
	size_t alignment_mask;
	void *(*chunkfun)(void *, size_t);
	void (*freefun)(void *, void *);
	void *extra_arg;
	unsigned use_extra_arg : 1, maybe_empty_object : 1, alloc_failed : 1;
};

extern void (*obstack_alloc_failed_handler)(void);
extern int obstack_exit_failure;

int _obstack_begin(struct obstack *, size_t, size_t, void *(*)(size_t), void (*)(void *));
int _obstack_begin_1(struct obstack *, size_t, size_t, void *(*)(void *, size_t), void (*)(void *, void *), void *);
void _obstack_newchunk(struct obstack *, size_t);
void _obstack_free(struct obstack *, void *);
void obstack_free_fn(struct obstack *, void *);
size_t _obstack_memory_used(struct obstack *);
int obstack_printf(struct obstack *, const char *, ...);
int obstack_vprintf(struct obstack *, const char *, va_list);

#define obstack_begin(h, size) _obstack_begin((h), (size), 0, (void *(*)(size_t))obstack_chunk_alloc, (void (*)(void *))obstack_chunk_free)
#define obstack_init(h) obstack_begin((h), 0)
#define obstack_specify_allocation(h, size, alignment, alloc, release) \
	_obstack_begin((h), (size), (alignment), (void *(*)(size_t))(alloc), (void (*)(void *))(release))
#define obstack_specify_allocation_with_arg(h, size, alignment, alloc, release, arg) \
	_obstack_begin_1((h), (size), (alignment), (void *(*)(void *, size_t))(alloc), (void (*)(void *, void *))(release), (arg))

#define obstack_base(h) ((void *)(h)->object_base)
#define obstack_next_free(h) ((void *)(h)->next_free)
#define obstack_alignment_mask(h) ((h)->alignment_mask)
#define obstack_chunk_size(h) ((h)->chunk_size)
#define obstack_object_size(h) ((size_t)((h)->next_free - (h)->object_base))
#define obstack_room(h) ((size_t)((h)->chunk_limit - (h)->next_free))
#define obstack_memory_used(h) _obstack_memory_used(h)

static __inline__ void obstack_make_room(struct obstack *h, size_t length)
{
	if (obstack_room(h) < length) _obstack_newchunk(h, length);
}

static __inline__ void obstack_blank_fast(struct obstack *h, ptrdiff_t length)
{
	h->next_free += length;
}

static __inline__ void obstack_blank(struct obstack *h, size_t length)
{
	obstack_make_room(h, length);
	obstack_blank_fast(h, length);
}

static __inline__ void obstack_grow(struct obstack *h, const void *data, size_t length)
{
	obstack_make_room(h, length);
	memcpy(h->next_free, data, length);
	h->next_free += length;
}

static __inline__ void obstack_grow0(struct obstack *h, const void *data, size_t length)
{
	obstack_make_room(h, length + 1);
	memcpy(h->next_free, data, length);
	h->next_free += length;
	*h->next_free++ = 0;
}

#define obstack_1grow_fast(h, c) ((void)(*(h)->next_free++ = (c)))

static __inline__ void obstack_1grow(struct obstack *h, int c)
{
	obstack_make_room(h, 1);
	obstack_1grow_fast(h, c);
}

#define obstack_ptr_grow_fast(h, p) do { const void *p_ = (p); memcpy((h)->next_free, &p_, sizeof p_); (h)->next_free += sizeof p_; } while (0)
#define obstack_int_grow_fast(h, i) do { int i_ = (i); memcpy((h)->next_free, &i_, sizeof i_); (h)->next_free += sizeof i_; } while (0)

static __inline__ void obstack_ptr_grow(struct obstack *h, const void *p)
{
	obstack_grow(h, &p, sizeof p);
}

static __inline__ void obstack_int_grow(struct obstack *h, int i)
{
	obstack_grow(h, &i, sizeof i);
}

static __inline__ void *obstack_finish(struct obstack *h)
{
	char *object = h->object_base;
	if (h->next_free == object) h->maybe_empty_object = 1;
	size_t pad = -(size_t)h->next_free & h->alignment_mask;
	h->next_free += pad < obstack_room(h) ? pad : obstack_room(h);
	h->object_base = h->next_free;
	return object;
}

static __inline__ void *obstack_alloc(struct obstack *h, size_t length)
{
	obstack_blank(h, length);
	return obstack_finish(h);
}

static __inline__ void *obstack_copy(struct obstack *h, const void *data, size_t length)
{
	obstack_grow(h, data, length);
	return obstack_finish(h);
}

static __inline__ void *obstack_copy0(struct obstack *h, const void *data, size_t length)
{
	obstack_grow0(h, data, length);
	return obstack_finish(h);
}

#define obstack_free(h, object) _obstack_free((h), (object))

#ifdef __cplusplus
}
#endif

#endif
