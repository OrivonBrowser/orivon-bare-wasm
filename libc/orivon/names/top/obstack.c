// The chunks of an obstack: a list, newest first, each as large as what must fit.
#include <obstack.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

#define DEFAULT_CHUNK 4064

static void failed(void)
{
	fputs("memory exhausted\n", stderr);
	exit(obstack_exit_failure);
}

void (*obstack_alloc_failed_handler)(void) = failed;
int obstack_exit_failure = EXIT_FAILURE;

static void *take(struct obstack *h, size_t size)
{
	return h->use_extra_arg ? h->chunkfun(h->extra_arg, size) : ((void *(*)(size_t))(void *)h->chunkfun)(size);
}

static void give(struct obstack *h, void *chunk)
{
	if (h->use_extra_arg) h->freefun(h->extra_arg, chunk);
	else ((void (*)(void *))(void *)h->freefun)(chunk);
}

static char *aligned(struct obstack *h, char *p)
{
	return p + (-(uintptr_t)p & h->alignment_mask);
}

static int begin(struct obstack *h, size_t size, size_t alignment)
{
	if (!alignment) alignment = _Alignof(max_align_t);
	h->alignment_mask = alignment - 1;
	h->chunk_size = size ? size : DEFAULT_CHUNK;
	h->maybe_empty_object = h->alloc_failed = 0;
	h->chunk = 0;
	struct _obstack_chunk *chunk = take(h, h->chunk_size);
	if (!chunk) obstack_alloc_failed_handler();
	h->chunk = chunk;
	chunk->prev = 0;
	chunk->limit = h->chunk_limit = (char *)chunk + h->chunk_size;
	h->object_base = h->next_free = aligned(h, chunk->contents);
	return 1;
}

int _obstack_begin(struct obstack *h, size_t size, size_t alignment, void *(*alloc)(size_t), void (*release)(void *))
{
	h->chunkfun = (void *(*)(void *, size_t))(void *)alloc;
	h->freefun = (void (*)(void *, void *))(void *)release;
	h->use_extra_arg = 0;
	return begin(h, size, alignment);
}

int _obstack_begin_1(struct obstack *h, size_t size, size_t alignment, void *(*alloc)(void *, size_t),
		void (*release)(void *, void *), void *arg)
{
	h->chunkfun = alloc;
	h->freefun = release;
	h->extra_arg = arg;
	h->use_extra_arg = 1;
	return begin(h, size, alignment);
}

void _obstack_newchunk(struct obstack *h, size_t length)
{
	struct _obstack_chunk *old = h->chunk, *chunk;
	size_t object = obstack_object_size(h);
	size_t size = object + length + h->alignment_mask + sizeof *chunk + (object >> 3) + 100;
	if (size < h->chunk_size) size = h->chunk_size;
	chunk = size > object ? take(h, size) : 0;
	if (!chunk) obstack_alloc_failed_handler();
	chunk->prev = old;
	chunk->limit = h->chunk_limit = (char *)chunk + size;
	char *base = aligned(h, chunk->contents);
	memcpy(base, h->object_base, object);
	// A chunk that held only the object that moved is given back.
	if (!h->maybe_empty_object && h->object_base == aligned(h, old->contents)) {
		chunk->prev = old->prev;
		give(h, old);
	}
	h->chunk = chunk;
	h->object_base = base;
	h->next_free = base + object;
	h->maybe_empty_object = 0;
}

void _obstack_free(struct obstack *h, void *object)
{
	struct _obstack_chunk *chunk = h->chunk;
	while (chunk && !((char *)object >= chunk->contents && (char *)object <= chunk->limit)) {
		struct _obstack_chunk *prev = chunk->prev;
		give(h, chunk);
		chunk = prev;
		h->maybe_empty_object = 1;
	}
	if (chunk) {
		h->object_base = h->next_free = object;
		h->chunk_limit = chunk->limit;
		h->chunk = chunk;
	} else if (object) abort();
	else h->chunk = 0;
}

size_t _obstack_memory_used(struct obstack *h)
{
	size_t total = 0;
	for (struct _obstack_chunk *c = h->chunk; c; c = c->prev) total += c->limit - (char *)c;
	return total;
}

int obstack_vprintf(struct obstack *h, const char *format, va_list args)
{
	va_list again;
	va_copy(again, args);
	int n = vsnprintf(0, 0, format, again);
	va_end(again);
	if (n < 0) return n;
	obstack_make_room(h, n + 1);
	vsnprintf(h->next_free, n + 1, format, args);
	h->next_free += n;
	return n;
}

int obstack_printf(struct obstack *h, const char *format, ...)
{
	va_list args;
	va_start(args, format);
	int n = obstack_vprintf(h, format, args);
	va_end(args);
	return n;
}
