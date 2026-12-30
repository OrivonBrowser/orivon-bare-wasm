// A structure of a program's own may have a member named lseek and call it, as Midnight Commander's file systems do.
// covers: f:lseek
#include <stdio.h>
#include <string.h>
#include <unistd.h>
struct kind { off_t (*lseek)(int, off_t, int); };
int main(void)
{
	struct kind k = { lseek };
	struct kind *p = &k;
	FILE *f = tmpfile();
	int fd = fileno(f);
	write(fd, "abcdef", 6);
	printf("%ld\n", (long)p->lseek(fd, 2, SEEK_SET));
	printf("%ld\n", (long)k.lseek(fd, 0, SEEK_CUR));
	printf("%ld\n", (long)lseek(fd, 0, SEEK_CUR));
	return 0;
}
