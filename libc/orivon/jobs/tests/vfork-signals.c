// build: fork
// The child of vfork() shares memory with its parent and nothing else: what it does to its signal actions and mask before
// execv() stays its own, as a shell relies on when it starts a command this way.
#include <signal.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile sig_atomic_t got;
static void handler(int n) { got = n; }

static void ran(const char *what)
{
	struct sigaction now;
	sigset_t mask;
	sigaction(SIGUSR1, 0, &now);
	sigaction(SIGPIPE, 0, &now);
	int pipe_default = now.sa_handler == SIG_DFL;
	sigaction(SIGUSR1, 0, &now);
	sigprocmask(SIG_BLOCK, 0, &mask);
	got = 0;
	raise(SIGUSR1);
	printf("%s: handled %d, its action %s, SIGPIPE %s, SIGTERM %s\n", what, got == SIGUSR1,
	       now.sa_handler == handler ? "kept" : "changed", pipe_default ? "default" : "changed",
	       sigismember(&mask, SIGTERM) ? "blocked" : "not blocked");
}

int main(int argc, char **argv)
{
	if (argc > 1) return 0;
	signal(SIGUSR1, handler);
	sigset_t all, old;
	sigfillset(&all);
	sigprocmask(SIG_BLOCK, &all, &old);
	pid_t child = vfork();
	if (child == 0) {
		signal(SIGUSR1, SIG_DFL);
		signal(SIGPIPE, SIG_IGN);
		sigset_t none;
		sigemptyset(&none);
		sigprocmask(SIG_SETMASK, &none, 0);
		execl(argv[0], argv[0], "child", (char *)0);
		_exit(127);
	}
	sigprocmask(SIG_SETMASK, &old, 0);
	waitpid(child, 0, 0);
	ran("after vfork and exec");
	/* The same with a child that only ends. */
	child = vfork();
	if (child == 0) {
		signal(SIGUSR1, SIG_IGN);
		_exit(0);
	}
	waitpid(child, 0, 0);
	ran("after vfork and _exit");
	/* A signal sent to the parent meanwhile is its own handler's, once it has its state back. */
	got = 0;
	child = vfork();
	if (child == 0) {
		signal(SIGUSR1, SIG_IGN);
		kill(getppid(), SIGUSR1);
		usleep(100000);
		_exit(0);
	}
	waitpid(child, 0, 0);
	printf("sent while lent: handled %d\n", got == SIGUSR1);
	return 0;
}
