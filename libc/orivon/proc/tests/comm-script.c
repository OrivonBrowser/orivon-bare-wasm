// The name a process goes by when a script, or another program, was started: after execv, after posix_spawn, through a link.
// build: fork
// covers: f:execv f:fork f:posix_spawn
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;
static void run (const char *path, int spawned)
{
	char *args[] = { (char *)path, 0 };
	pid_t pid;
	if (spawned) posix_spawn(&pid, path, 0, 0, args, environ);
	else if ((pid = fork()) == 0) { execv(path, args); _exit(127); }
	waitpid(pid, 0, 0);
}
int main (int argc, char **argv)
{
	setvbuf(stdout, 0, _IONBF, 0);
	if (argc > 1) return 0;
	FILE *f = fopen("a-script-with-a-long-name", "w");
	fputs("#!/bin/sh\nread name < /proc/$$/comm\necho \"$name\"\n", f);
	fclose(f);
	chmod("a-script-with-a-long-name", 0755);
	symlink("a-script-with-a-long-name", "short");
	run("./a-script-with-a-long-name", 0);
	run("./a-script-with-a-long-name", 1);
	run("./short", 0);
	run("./short", 1);
	unlink("short");
	unlink("a-script-with-a-long-name");
	return 0;
}
