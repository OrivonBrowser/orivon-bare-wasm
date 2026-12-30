// build: fork
// A signal the program catches, pending in a vfork child: the handler runs in the child before it replaces itself,
// and the new program is not ended by it.
// covers: f:raise
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile int ran, in_child;
static void take(int sig) { ran++; }

static void once(const char *self, const char *what)
{
	ran = 0;
	int status;
	pid_t child = vfork();
	if (child == 0) {
		if (!strcmp(what, "self")) raise(SIGUSR1);
		else kill(getpid(), SIGUSR1);
		in_child = ran;
		execl("/proc/self/exe", self, "after", (char *)0);
		_exit(9);
	}
	waitpid(child, &status, 0);
	printf("%s: handler in the child %d, new program %s %d\n", what, in_child,
		WIFSIGNALED(status) ? "ended by signal" : "exit", WIFSIGNALED(status) ? WTERMSIG(status) : WEXITSTATUS(status));

	// The same while the signal is blocked: it stays pending, and the new program takes its default action when it unblocks.
}

int main(int argc, char **argv)
{
	setvbuf(stdout, 0, _IONBF, 0);
	if (argc > 1) { usleep(100000); return 3; }
	signal(SIGUSR1, take);
	once(argv[0], "kill");
	once(argv[0], "self");
	// Sent by another to a child that does not call anything before exec.
	ran = 0;
	int go[2], status;
	pipe(go);
	pid_t parent = getpid();
	pid_t sender = fork();
	if (sender == 0) {
		pid_t victim;
		read(go[0], &victim, sizeof victim);
		kill(victim, SIGUSR1);
		_exit(0);
	}
	pid_t child = vfork();
	if (child == 0) {
		pid_t me = getpid();
		write(go[1], &me, sizeof me);
		for (volatile long i = 0; i < 100000000; i++);
		execl("/proc/self/exe", argv[0], "after", (char *)0);
		_exit(9);
	}
	waitpid(child, &status, 0);
	waitpid(sender, 0, 0);
	printf("sent: handler %d, new program %s\n", ran, WIFSIGNALED(status) ? "ended by signal" : "ran");
	return 0;
}
