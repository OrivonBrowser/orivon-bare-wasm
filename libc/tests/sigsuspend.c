#include <pthread.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>
#include "check.h"

static volatile sig_atomic_t hits;
static void on_usr1(int sig) { (void)sig; hits++; }

static long ms(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

static pthread_t main_thread;
static void *later(void *arg)
{
	(void)arg;
	usleep(300000);
	pthread_kill(main_thread, SIGUSR1);
	return 0;
}

int main(void)
{
	struct sigaction sa = { .sa_handler = on_usr1 };
	sigset_t usr1, none, now;
	pthread_t t;
	long start;
	int r;

	sigaction(SIGUSR1, &sa, 0);
	sigemptyset(&none);
	sigemptyset(&usr1);
	sigaddset(&usr1, SIGUSR1);
	sigprocmask(SIG_BLOCK, &usr1, 0);

	raise(SIGUSR1);
	CHECK(hits == 0, "a blocked signal waits");
	errno = 0;
	r = sigsuspend(&none);
	CHECK(r == -1 && errno == EINTR, "pending signal: -1 with EINTR");
	CHECK(hits == 1, "pending signal: handler ran");
	sigprocmask(SIG_BLOCK, 0, &now);
	CHECK(sigismember(&now, SIGUSR1) == 1, "mask restored");

	main_thread = pthread_self();
	pthread_create(&t, 0, later, 0);
	start = ms();
	errno = 0;
	r = sigsuspend(&none);
	CHECK(r == -1 && errno == EINTR, "signal sent later: -1 with EINTR");
	CHECK(hits == 2, "signal sent later: handler ran");
	CHECK(ms() - start >= 250, "signal sent later: it waited");
	pthread_join(t, 0);
	DONE();
}
