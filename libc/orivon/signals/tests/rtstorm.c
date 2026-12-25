// build: fork
// Real-time signals sent one after another by another process while the handler is running or about to: each arrives
// once, with its own value, in the order sent.
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

#define EACH 300

static volatile int seen[2], last[2], wrong, zero;

static void take(int sig, siginfo_t *info, void *context)
{
	int which = sig - SIGRTMIN, value = info->si_value.sival_int;
	if (value == 0) zero++;
	else if (value != last[which] + 1) wrong++;
	last[which] = value;
	seen[which]++;
}

static void run(int flags, int kinds)
{
	struct sigaction sa = { .sa_sigaction = take, .sa_flags = SA_SIGINFO | flags };
	sigemptyset(&sa.sa_mask);
	sigaction(SIGRTMIN, &sa, 0);
	sigaction(SIGRTMIN + 1, &sa, 0);
	seen[0] = seen[1] = last[0] = last[1] = wrong = zero = 0;
	pid_t parent = getpid(), child = fork();
	if (child == 0) {
		for (int i = 1; i <= EACH; i++)
			for (int k = 0; k < kinds; k++)
				while (sigqueue(parent, SIGRTMIN + k, (union sigval){ .sival_int = i }) && errno == EAGAIN) usleep(1000);
		_exit(0);
	}
	int status;
	while (waitpid(child, &status, 0) < 0 && errno == EINTR);
	for (int i = 0; i < 200 && (seen[0] < EACH || (kinds > 1 && seen[1] < EACH)); i++) usleep(5000);
	usleep(20000);
	printf("kinds %d: %d %d, out of order %d, without value %d\n", kinds, seen[0], seen[1], wrong, zero);
}

int main(void)
{
	setvbuf(stdout, 0, _IONBF, 0);
	run(0, 1);
	run(SA_RESTART, 2);
	return 0;
}
