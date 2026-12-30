// How deep one thread goes: 5000 calls run, and recursion with no end is SIGSEGV, which the parent sees.
// covers: l:29
// build: fork
#include <signal.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile int limit;
static int down(int n) {
	volatile char pad[64];
	pad[0] = n;
	if (n == limit) return n;
	int got = down(n + 1);
	return got + pad[0] - (char)n;
}

int main(void) {
	limit = 5000;
	printf("5000 deep: %d\n", down(0));
	fflush(stdout);
	pid_t child = fork();
	if (!child) {
		limit = -1;
		printf("returned %d\n", down(0));
		_exit(0);
	}
	int status = 0;
	waitpid(child, &status, 0);
	printf("no end: signal %d\n", WIFSIGNALED(status) && WTERMSIG(status) == SIGSEGV);
	return 0;
}
