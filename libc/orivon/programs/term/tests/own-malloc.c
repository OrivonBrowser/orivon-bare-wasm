// A program that brings its own allocator, as bash does: the library's own calls use it too, and it may hand out
// memory that is not zero.
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>

static _Alignas(4096) char heap[1 << 20];
static size_t used, mallocs, frees;

static void *take(size_t n, size_t align)
{
	used = (used + 16 + align - 1) & ~(align - 1);
	if (used + n > sizeof heap) { errno = ENOMEM; return 0; }
	void *p = heap + used;
	((size_t *)p)[-1] = n;
	memset(p, 0xdf, n);	// as bash's allocator fills what it gives
	used += n;
	mallocs++;
	return p;
}
void *malloc(size_t n) { return take(n, 16); }
void free(void *p) { if (p) frees++; }
void *calloc(size_t a, size_t b) { void *p = take(a * b, 16); if (p) memset(p, 0, a * b); return p; }
void *realloc(void *old, size_t n)
{
	void *p = take(n, 16);
	if (p && old) memcpy(p, old, ((size_t *)old)[-1] < n ? ((size_t *)old)[-1] : n);
	return p;
}
int posix_memalign(void **out, size_t align, size_t n)
{
	void *p = take(n, align);
	if (!p) return ENOMEM;
	*out = p;
	return 0;
}

static int ours(const void *p) { return (const char *)p >= heap && (const char *)p < heap + sizeof heap; }

int main(void)
{
	char *s = strdup("a copy the library makes");
	void *a = 0;
	posix_memalign(&a, 64, 128);
	printf("strdup %d, posix_memalign %d %d\n", ours(s), ours(a), (uintptr_t)a % 64 == 0);
	int fd = open("made", O_WRONLY | O_CREAT, 0600);
	printf("open %d\n", fd >= 0);
	unlink("made");
	char *here = getcwd(0, 0);
	printf("getcwd %d\n", ours(here));
	free(here);
	free(s);
	free(a);
	printf("frees %d, mallocs %d\n", frees >= 2, mallocs >= 2);
	return 0;
}
