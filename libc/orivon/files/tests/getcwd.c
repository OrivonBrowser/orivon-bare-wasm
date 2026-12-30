// getcwd with and without a buffer: what a program gets for each size, and the errors it checks.
// covers: f:chdir
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void show(const char *what, char *buf, size_t size)
{
	errno = 0;
	char *path = getcwd(buf, size);
	const char *tail = path ? strrchr(path, '/') : NULL;
	printf("%s: %s\n", what, path ? tail : errno == ERANGE ? "ERANGE" : errno == EINVAL ? "EINVAL" : "other");
	if (path && !buf) free(path);
}

int main(void)
{
	mkdir("getcwd-folder", 0755);
	if (chdir("getcwd-folder")) return 1;
	char big[4096], small[4];
	show("buffer", big, sizeof big);
	show("small buffer", small, sizeof small);
	show("buffer of 0", big, 0);
	show("no buffer, 0", NULL, 0);
	show("no buffer, 4096", NULL, 4096);
	show("no buffer, 4", NULL, 4);
	return 0;
}
