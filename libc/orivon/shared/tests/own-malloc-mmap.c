// A program whose own allocator takes its memory from mmap, as jemalloc, mimalloc and tcmalloc do when they replace
// malloc: mmap must not ask that allocator for its own bookkeeping.
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <unistd.h>

#define CHUNK (1u << 20)
static unsigned char *chunk;
static size_t left;

static void *take(size_t n, size_t align)
{
	if (n > SIZE_MAX / 2) { errno = ENOMEM; return 0; }
	size_t pad = (align - ((uintptr_t)(chunk + 16) & (align - 1))) & (align - 1);
	if (!chunk || n + pad + 16 > left) {
		size_t size = n + align + 16 > CHUNK ? n + align + 16 : CHUNK;
		void *got = mmap(0, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
		if (got == MAP_FAILED) { errno = ENOMEM; return 0; }
		chunk = got;
		left = size;
		pad = (align - ((uintptr_t)(chunk + 16) & (align - 1))) & (align - 1);
	}
	unsigned char *p = chunk + 16 + pad;
	((size_t *)p)[-1] = n;
	chunk = p + n;
	left -= 16 + pad + n;
	return p;
}
void *malloc(size_t n) { return take(n, 16); }
void free(void *p) { (void)p; }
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

int main(void)
{
	char *first = malloc(100);
	printf("first malloc %d\n", first != 0);
	char *s = strdup("a copy the library makes");
	printf("strdup %d\n", s && !strcmp(s, "a copy the library makes"));
	// More mappings than a first table holds, every one kept and written.
	enum { N = 600 };
	static char *maps[N];
	int good = 1;
	for (int i = 0; i < N; i++) {
		maps[i] = mmap(0, 1, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
		good = good && maps[i] != MAP_FAILED;
		if (maps[i] != MAP_FAILED) maps[i][0] = (char)i;
	}
	for (int i = 0; i < N && good; i++) good = maps[i][0] == (char)i;
	printf("%d mappings %d\n", N, good);
	for (int i = 0; i < N; i += 2) munmap(maps[i], 1);
	printf("then another %d\n", malloc(2 * CHUNK) != 0);
	// A shared file mapping's own bookkeeping asks malloc, which maps while mmap is working.
	int fd = open("made", O_RDWR | O_CREAT, 0600);
	ftruncate(fd, 4096);
	left = 0;
	char *file = mmap(0, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	printf("file mapped %d\n", file != MAP_FAILED);
	file[0] = 'x';
	munmap(file, 4096);
	char byte = 0;
	pread(fd, &byte, 1, 0);
	printf("written back %d\n", byte == 'x');
	close(fd);
	unlink("made");
	// Memory runs out: each asks for itself and is told so.
	struct rlimit limit = { 384u << 20, 384u << 20 };
	setrlimit(RLIMIT_AS, &limit);
	int made = 0;
	while (made < 100000 && malloc(CHUNK / 2)) made++;
	printf("malloc ends %d with ENOMEM %d\n", made > 10 && made < 100000, errno == ENOMEM);
	void *more = mmap(0, 64 * CHUNK, PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	printf("mmap says ENOMEM %d\n", more == MAP_FAILED && errno == ENOMEM);
	fflush(stdout);
	return 0;
}
