// What an ordinary user is refused or told: raising a ceiling, the parent's group, and what `sh` adds to no environment.
// build: fork
// covers: f:getpgid f:getpgrp f:getppid f:posix_spawn f:waitpid
#include <errno.h>
#include <spawn.h>
#include <stdio.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
#include "errname.h"

static void say(const char *what, int which, rlim_t cur, rlim_t max)
{
	struct rlimit r = { cur, max };
	errno = 0;
	int answered = setrlimit(which, &r);
	printf("%s: %d %s\n", what, answered, answered ? errname(errno) : "");
}

int main(void)
{
	setvbuf(stdout, 0, _IONBF, 0);
	struct rlimit files;
	getrlimit(RLIMIT_NOFILE, &files);
	say("raise the ceiling", RLIMIT_NOFILE, files.rlim_cur, files.rlim_max + 1);
	say("raise the ceiling to infinity", RLIMIT_NOFILE, files.rlim_cur, RLIM_INFINITY);
	say("soft over the ceiling", RLIMIT_NOFILE, files.rlim_max + 1, files.rlim_max);
	say("lower the soft", RLIMIT_NOFILE, 64, files.rlim_max);
	say("raise the soft again", RLIMIT_NOFILE, files.rlim_cur, files.rlim_max);
	struct rlimit cpu;
	getrlimit(RLIMIT_CPU, &cpu);
	say("lower the CPU ceiling", RLIMIT_CPU, 100000, 100000);
	say("and raise it again", RLIMIT_CPU, 100000, 200000);

	printf("the parent's group is found: %d\n", getpgid(getppid()) > 0);
	pid_t child = fork();
	if (!child) {
		printf("a child sees its parent's group as its own: %d\n", getpgid(getppid()) == getpgrp());
		_exit(0);
	}
	waitpid(child, 0, 0);

	char *argv[] = { "sh", "-c", "env | grep -c . ; env | cut -d= -f1", 0 }, *none[] = { 0 };
	if (posix_spawn(&child, "/bin/sh", 0, 0, argv, none) == 0) waitpid(child, 0, 0);
	return 0;
}
