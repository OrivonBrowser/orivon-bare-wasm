// build: fork
// What a program run by exec finds in its environment: what the caller has at that moment.
// env: SEEN=start
// covers: f:clearenv f:execl f:execv f:execve f:execvp
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static void show(const char *how) {
	const char *seen = getenv("SEEN"), *added = getenv("ADDED");
	printf("%s: SEEN=%s ADDED=%s\n", how, seen ? seen : "-", added ? added : "-");
}

static const char *const name[] = { "execv", "execl", "execve", "execve NULL", "execvp", "execv after clearenv" };

static void run(const char *self, int how) {
	fflush(stdout);
	pid_t pid = fork();
	if (pid == 0) {
		char *args[] = { (char *)self, (char *)name[how], 0 };
		char *given[] = { "ADDED=given", 0 };
		if (how == 0) execv(self, args);
		if (how == 1) execl(self, self, name[how], (char *)0);
		if (how == 2) execve(self, args, given);
		if (how == 3) execve(self, args, 0);
		if (how == 4) execvp(self, args);
		if (how == 5) { clearenv(); execv(self, args); }
		_exit(127);
	}
	int status;
	waitpid(pid, &status, 0);
	if (status) printf("child %d ended with %d\n", how, status);
}

int main(int argc, char **argv) {
	if (argc > 1) { show(argv[1]); return 0; }
	setenv("SEEN", "changed", 1);
	setenv("ADDED", "since", 1);
	for (int how = 0; how < 6; how++) run("/proc/self/exe", how);
	return 0;
}
