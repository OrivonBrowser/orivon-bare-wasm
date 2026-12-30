// When memory is full a mapping is made of what the program freed. It is still a mapping: MAP_FIXED over it and
// mremap onto it replace it, as allocators that decommit and recommit do.
// covers: f:munmap
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/resource.h>

#define MB (1u << 20)

int main(void)
{
	struct rlimit limit = { 256u << 20, 256u << 20 };
	setrlimit(RLIMIT_AS, &limit);
	static void *held[1024];
	int n = 0;
	while (n < 1024 && (held[n] = malloc(MB))) memset(held[n++], 1, 1);
	printf("memory fills %d\n", n > 10 && n < 1024);
	while (n) free(held[--n]);

	char *p = mmap(0, MB, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	printf("mapped %d\n", p != MAP_FAILED);
	memset(p, 7, MB);
	char *q = mmap(p, MB, PROT_NONE, MAP_FIXED | MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	printf("decommitted in place %d\n", q == p);
	q = mmap(p, MB, PROT_READ | PROT_WRITE, MAP_FIXED | MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	printf("recommitted zero %d\n", q == p && q[0] == 0 && q[MB - 1] == 0);
	q = mmap(p + MB / 2, MB / 4, PROT_READ | PROT_WRITE, MAP_FIXED | MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	printf("a part of it too %d\n", q == p + MB / 2);

	char *from = mmap(0, MB, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	printf("another %d\n", from != MAP_FAILED);
	memset(from, 9, MB);
	char *moved = mremap(from, MB, MB, MREMAP_MAYMOVE | MREMAP_FIXED, p);
	printf("moved onto the first %d\n", moved == p && p[0] == 9 && p[MB - 1] == 9);
	printf("unmapped %d\n", munmap(p, MB) == 0);
	void *again = malloc(MB);
	printf("malloc has it back %d\n", again != 0);
	return 0;
}
