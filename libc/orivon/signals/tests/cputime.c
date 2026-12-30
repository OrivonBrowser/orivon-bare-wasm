// Processor time counts computing, not sleeping or waiting.
// build: fork
// covers: f:fork f:write
#include <pthread.h>
#include <stdio.h>
#include <sys/resource.h>
#include <sys/times.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static double sec(struct timespec a) { return a.tv_sec + a.tv_nsec / 1e9; }
static double of(clockid_t id) { struct timespec t; clock_gettime(id, &t); return sec(t); }
static double rused(int who)
{
	struct rusage u;
	getrusage(who, &u);
	return u.ru_utime.tv_sec + u.ru_stime.tv_sec + (u.ru_utime.tv_usec + u.ru_stime.tv_usec) / 1e6;
}
static double used_times(void)
{
	struct tms t;
	times(&t);
	return (double)(t.tms_utime + t.tms_stime) / sysconf(_SC_CLK_TCK);
}

struct marks { double process, thread, clocked, usage, times; };
static struct marks mark(void)
{
	return (struct marks){ of(CLOCK_PROCESS_CPUTIME_ID), of(CLOCK_THREAD_CPUTIME_ID), (double)clock() / CLOCKS_PER_SEC, rused(RUSAGE_SELF), used_times() };
}
static void say(const char *what, struct marks before, int busy)
{
	struct marks now = mark();
	double low = busy ? 0.3 : -0.001, high = busy ? 100 : 0.25;
#define OK(f) (now.f - before.f >= low && now.f - before.f < high)
	printf("%s: process %d, thread %d, clock %d, getrusage %d, times %d\n", what, OK(process), OK(thread), OK(clocked), OK(usage), OK(times));
}

static void compute(double seconds)
{
	volatile unsigned long n = 0;
	double until = of(CLOCK_MONOTONIC) + seconds;
	while (of(CLOCK_MONOTONIC) < until)
		for (int i = 0; i < 1000000; i++) n++;
}

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t never = PTHREAD_COND_INITIALIZER;
static void *sleeper(void *arg) { sleep(1); return arg; }
static void *worker(void *arg) { compute(1); return arg; }

int main(void)
{
	struct marks m = mark();
	sleep(1);
	say("sleeping", m, 0);

	m = mark();
	compute(1);
	say("computing", m, 1);

	int fds[2];
	pipe(fds);
	if (!fork()) { sleep(1); write(fds[1], "x", 1); _exit(0); }
	m = mark();
	char c;
	read(fds[0], &c, 1);
	say("waiting on a pipe", m, 0);
	wait(0);

	struct timespec until;
	clock_gettime(CLOCK_REALTIME, &until);
	until.tv_sec += 1;
	m = mark();
	pthread_mutex_lock(&lock);
	pthread_cond_timedwait(&never, &lock, &until);
	pthread_mutex_unlock(&lock);
	say("waiting on a condition", m, 0);

	pthread_t t;
	double process = of(CLOCK_PROCESS_CPUTIME_ID), mine = of(CLOCK_THREAD_CPUTIME_ID);
	pthread_create(&t, 0, worker, 0);
	pthread_join(t, 0);
	printf("a thread computes: process counts it %d, the caller does not %d\n", of(CLOCK_PROCESS_CPUTIME_ID) - process > 0.3, of(CLOCK_THREAD_CPUTIME_ID) - mine < 0.25);

	pthread_create(&t, 0, sleeper, 0);
	m = mark();
	pthread_join(t, 0);
	say("a thread sleeps", m, 0);

	if (!fork()) { compute(1); _exit(0); }
	wait(0);
	printf("a child computed: children %d\n", rused(RUSAGE_CHILDREN) > 0.3);
	return 0;
}
