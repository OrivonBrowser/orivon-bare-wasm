// build: fork
// A program whose first path call is a relative chdir: the folder is taken once, and the next one from there.
// covers: f:mkdir
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static void there(const char *what, int failed) {
	char cwd[256];
	const char *end = getcwd(cwd, sizeof cwd) ? strrchr(cwd, '/') : NULL;
	printf("%s: %s, in %s\n", what, failed ? strerror(errno) : "ok", end ? end + 1 : "?");
}

int main(void) {
	// The folders are made by a child, so that this process has asked nothing about paths.
	pid_t pid = fork();
	if (pid == 0) _exit(mkdir("cd-outer", 0755) | mkdir("cd-outer/cd-inner", 0755));
	waitpid(pid, 0, 0);
	there("down", chdir("cd-outer"));
	there("down again", chdir("./cd-inner"));
	there("up", chdir(".."));
	struct stat st;
	there("a relative name after it", stat("cd-inner", &st));
	rmdir("cd-inner");
	chdir("..");
	rmdir("cd-outer");
	return 0;
}
