#include <signal.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#include "check.h"

static volatile sig_atomic_t hits;
static void on_alarm(int sig) { (void)sig; hits++; }

static long ms(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

/* Calls the host every 10 ms, where signals arrive. */
static void pass(long duration) { long end = ms() + duration; while (ms() < end) usleep(10000); }
static void until(int n, long limit) { long end = ms() + limit; while (hits < n && ms() < end) usleep(10000); }

int main(void)
{
	struct itimerval it = { 0 }, old = { 0 };
	long start, took;
	unsigned left;

	signal(SIGALRM, on_alarm);

	CHECK(alarm(10) == 0, "alarm: none before");
	left = alarm(0);
	CHECK(left == 10, "alarm(0) answers what was left");

	hits = 0;
	start = ms();
	alarm(1);
	until(1, 3000);
	took = ms() - start;
	CHECK(hits == 1 && took >= 950 && took < 2500, "alarm(1) fires after a second");
	pass(1300);
	CHECK(hits == 1, "alarm(1) fires once");

	hits = 0;
	it.it_value.tv_usec = 200000;
	start = ms();
	CHECK(setitimer(ITIMER_REAL, &it, 0) == 0, "one-shot setitimer");
	CHECK(getitimer(ITIMER_REAL, &old) == 0 && old.it_value.tv_usec > 0 && old.it_value.tv_usec <= 200000, "getitimer answers what is left");
	until(1, 2000);
	CHECK(hits == 1 && ms() - start >= 190, "one-shot fires after its delay");
	pass(600);
	CHECK(hits == 1, "one-shot fires once");

	hits = 0;
	it.it_value.tv_usec = 100000;
	it.it_interval.tv_usec = 400000;
	start = ms();
	setitimer(ITIMER_REAL, &it, 0);
	until(1, 2000);
	took = ms() - start;
	CHECK(hits == 1 && took >= 90 && took < 380, "first delay, not the interval");
	until(3, 3000);
	took = ms() - start;
	CHECK(hits == 3 && took >= 880, "then every interval");

	it.it_value.tv_usec = 0;
	it.it_interval.tv_usec = 0;
	setitimer(ITIMER_REAL, &it, &old);
	CHECK(old.it_interval.tv_usec == 400000, "old value carries the interval");
	hits = 0;
	pass(700);
	CHECK(hits == 0, "a zero value stops it");
	DONE();
}
