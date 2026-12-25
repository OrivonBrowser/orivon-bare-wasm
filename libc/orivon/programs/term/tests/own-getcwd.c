// A program that brings its own getcwd, as bash does when configure finds the system's wanting. The library's path
// calls must not come back through it.
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int calls;
char *getcwd(char *buf, size_t size)
{
	calls++;
	DIR *d = opendir(".");
	if (d) closedir(d);
	return d && buf && size > 1 ? strcpy(buf, "?") : 0;
}

int main(void)
{
	mkdir("sub", 0700);
	int moved = chdir("sub");
	int made = open("f", O_WRONLY | O_CREAT, 0600);
	struct stat s;
	int seen = stat("../sub/f", &s);
	int up = chdir("..");
	printf("chdir %d, open %d, stat %d, up %d\n", moved, made >= 0, seen, up);
	printf("own getcwd ran %d times\n", calls);
	unlink("sub/f");
	rmdir("sub");
	return 0;
}
