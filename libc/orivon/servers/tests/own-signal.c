// A program may have a signal() of its own, the reliable-signal wrapper many daemons carry, and still use SIG_IGN and SIG_ERR.
// flags: -O1
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <unistd.h>

typedef void Sigfunc(int);
static int calls, got;

Sigfunc *signal(int signo, Sigfunc *func) {
	struct sigaction act, old;
	calls++;
	act.sa_handler = func;
	sigemptyset(&act.sa_mask);
	act.sa_flags = 0;
	if (sigaction(signo, &act, &old) < 0) return SIG_ERR;
	return old.sa_handler;
}

static void handle(int sig) { got = sig; }

int main(void) {
	printf("default before: %d\n", signal(SIGINT, SIG_IGN) == SIG_DFL);
	raise(SIGINT);
	printf("ignored, still here\n");
	printf("ignore before: %d\n", signal(SIGINT, handle) == SIG_IGN);
	raise(SIGINT);
	printf("handled: %d\n", got == SIGINT);
	printf("handler before: %d\n", signal(SIGINT, SIG_DFL) == handle);
	printf("kill: %d\n", signal(SIGKILL, SIG_IGN) == SIG_ERR && errno == EINVAL);
	signal(SIGPIPE, SIG_IGN);
	int fd[2];
	if (pipe(fd) != 0) return 1;
	close(fd[0]);
	printf("epipe: %d\n", write(fd[1], "x", 1) == -1 && errno == EPIPE);
	printf("own signal() was called: %d\n", calls);
	return 0;
}
