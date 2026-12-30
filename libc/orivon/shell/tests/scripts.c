// build: fork
// Running scripts: with and without a #! line, an argument on that line, a script run by a script, and env.
// covers: f:chdir
#include <errno.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

static void script(const char *name, const char *text)
{
	FILE *f = fopen(name, "w");
	fputs(text, f);
	fclose(f);
	chmod(name, 0755);
}

static void wait_for(pid_t pid)
{
	int status = 0;
	waitpid(pid, &status, 0);
	printf("[exit %d]\n", WEXITSTATUS(status));
}

static void spawn(const char *file, int search, char *const argv[])
{
	pid_t pid;
	fflush(stdout);
	int e = search ? posix_spawnp(&pid, file, NULL, NULL, argv, environ) : posix_spawn(&pid, file, NULL, NULL, argv, environ);
	if (e) printf("%s: %s\n", file, e == ENOEXEC ? "ENOEXEC" : e == ENOENT ? "ENOENT" : e == EACCES ? "EACCES" : "other");
	else wait_for(pid);
}

int main(void)
{
	mkdir("/tmp/scripts-t", 0755);
	if (chdir("/tmp/scripts-t")) return 1;
	script("plain", "echo plain: $0 \"$@\" | sed 's|/tmp/scripts-t/||'\n");
	script("with-sh", "#!/bin/sh\necho sh: $1\n");
	script("flagged", "#!/bin/sh -e\nfalse\necho not reached\n");
	script("by-env", "#!/usr/bin/env sh\necho env: $1\n");
	script("outer", "#!/bin/sh\n./with-sh from-outer\n./plain from-outer\n");
	script("nested", "#!/tmp/scripts-t/with-sh\n");
	script("missing", "#!/no/such/interpreter\n");

	spawn("./with-sh", 0, (char *[]){ "with-sh", "a", NULL });
	spawn("./flagged", 0, (char *[]){ "flagged", NULL });
	spawn("./by-env", 0, (char *[]){ "by-env", "b", NULL });
	spawn("./outer", 0, (char *[]){ "outer", NULL });
	spawn("./nested", 0, (char *[]){ "nested", NULL });
	spawn("./missing", 0, (char *[]){ "missing", NULL });
	spawn("./plain", 0, (char *[]){ "plain", NULL });
	spawn("./plain", 1, (char *[]){ "plain", NULL });

	fflush(stdout);
	setenv("PATH", "/tmp/scripts-t:/usr/bin:/bin", 1);
	pid_t pid = fork();
	if (!pid) {
		execvp("plain", (char *[]){ "plain", "one", "two words", NULL });
		printf("execvp failed: %d\n", errno == ENOEXEC);
		_exit(9);
	}
	wait_for(pid);
	fflush(stdout);
	pid = fork();
	if (!pid) {
		execv("./plain", (char *[]){ "plain", NULL });
		printf("execv: ENOEXEC %d\n", errno == ENOEXEC);
		fflush(stdout);
		_exit(8);
	}
	wait_for(pid);
	fflush(stdout);
	pid = fork();
	if (!pid) {
		execl("/usr/bin/env", "env", "-i", "A=1", "sh", "-c", "echo A=$A", (char *)NULL);
		_exit(7);
	}
	wait_for(pid);

	const char *names[] = { "plain", "with-sh", "flagged", "by-env", "outer", "nested", "missing" };
	for (int i = 0; i < 7; i++) unlink(names[i]);
	if (chdir("/tmp")) return 1;
	rmdir("scripts-t");
	return 0;
}
