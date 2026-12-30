// A working folder that has been removed has no path: getcwd and realpath(".") say ENOENT, so that readlink -e . fails,
// while the program can still leave it by "..".
// build: fork
// covers: f:getcwd f:realpath
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static void ask (const char *what, const char *result)
{
	printf("%s: %s\n", what, result ? "a path" : strerror(errno));
}

int main (void)
{
	char buf[PATH_MAX];
	mkdir("gone", 0777);
	if (chdir("gone") != 0) { perror("chdir"); return 1; }
	ask("getcwd before", getcwd(buf, sizeof buf));
	printf("rmdir: %d\n", rmdir("../gone"));
	ask("getcwd", getcwd(buf, sizeof buf));
	ask("realpath .", realpath(".", buf));
	ask("realpath \"./\"", realpath("./", buf));
	fflush(stdout);
	if (fork() == 0) { ask("getcwd in a child", getcwd(buf, sizeof buf)); fflush(stdout); _exit(0); }
	wait(NULL);
	printf("chdir ..: %d\n", chdir(".."));
	ask("getcwd after", getcwd(buf, sizeof buf));
	return 0;
}
