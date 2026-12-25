// A loop that makes no call hears the timer it armed, with nothing set in the environment.
#include <signal.h>
#include <stdio.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t got;
static void take(int sig) { got = sig; }

static void spin(const char *what)
{
	volatile unsigned long long n = 0;
	while (!got && n < 2000000000000ULL) n++;
	printf("%s: %s\n", what, got == SIGALRM ? "SIGALRM" : got == SIGVTALRM ? "SIGVTALRM" : "nothing");
	got = 0;
}

int main(void)
{
	signal(SIGALRM, take);
	signal(SIGVTALRM, take);
	alarm(1);
	spin("alarm");
	ualarm(100000, 0);
	spin("ualarm");
	struct itimerval one = { .it_value = { 0, 100000 } };
	setitimer(ITIMER_REAL, &one, 0);
	spin("setitimer");
	setitimer(ITIMER_VIRTUAL, &one, 0);
	spin("virtual");
	timer_t timer;
	struct itimerspec soon = { .it_value = { 0, 100000000 } };
	timer_create(CLOCK_MONOTONIC, 0, &timer);
	timer_settime(timer, 0, &soon, 0);
	spin("timer_create");
	return 0;
}
