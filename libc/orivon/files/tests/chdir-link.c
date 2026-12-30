// After chdir through a symbolic link the working folder is where the link leads: names are looked up there, and a
// link that leads to its own folder can be followed any number of times.
// covers: f:access f:chdir
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static const char *last(void)
{
	static char now[PATH_MAX];
	return getcwd(now, sizeof now) ? strrchr(now, '/') : "?";
}

int main(void)
{
	mkdir("chdir-link", 0755);
	if (chdir("chdir-link")) return 1;
	mkdir("real", 0755);
	mkdir("real/inner", 0755);
	symlink("real/inner", "ln");
	symlink(".", "self");
	int i = 0;
	while (i < 100 && chdir("self") == 0) i++;
	printf("through its own link %d times, in %s\n", i, last());
	if (chdir("ln")) return 2;
	printf("in %s\n", last());
	printf("up is real: %d\n", chdir("..") == 0 && access("inner", F_OK) == 0);
	printf("in %s\n", last());
	return 0;
}
