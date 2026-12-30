// build: fork
// flags: -O2
// limit: 90
// A handled timer signal never ends a program that computes for long, also where it was first held back by the mask, or
// where the same signal had been sent with kill() before.
// covers: f:timer_create
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t ticks;
static void on_signal(int sig) { ticks++; }
static unsigned block[1 << 16];
static volatile unsigned sink;

static double now(void) {
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec + t.tv_nsec / 1e9;
}
// Loops that only count, a tenth of a second or so each, with nowhere a signal could be taken.
static __attribute__((noinline)) unsigned count(unsigned rounds) {
	unsigned s = 0;
	for (unsigned i = 0; i < rounds; i++) s = s * 31 + block[i & 0xffff];
	return s;
}
static void busy(double seconds) {
	for (double end = now() + seconds; now() < end;) sink += count(100000000);
}
int main(void) {
	setvbuf(stdout, 0, _IOLBF, 0);
	signal(SIGALRM, on_signal);
	for (unsigned i = 0; i < 1 << 16; i++) block[i] = i + (unsigned)getpid() % 2;
	struct itimerval ten = { { 0, 10000 }, { 0, 10000 } };
	sigset_t alarm_only;
	sigemptyset(&alarm_only);
	sigaddset(&alarm_only, SIGALRM);

	sigprocmask(SIG_BLOCK, &alarm_only, 0);
	setitimer(ITIMER_REAL, &ten, 0);
	usleep(50000);
	sigprocmask(SIG_UNBLOCK, &alarm_only, 0);
	busy(5);
	puts("held back by the mask, then taken");

	signal(SIGUSR1, on_signal);
	kill(getpid(), SIGUSR1);
	struct sigevent event;
	memset(&event, 0, sizeof event);
	event.sigev_notify = SIGEV_SIGNAL;
	event.sigev_signo = SIGUSR1;
	timer_t timer;
	if (timer_create(CLOCK_MONOTONIC, &event, &timer)) return 1;
	struct itimerspec every = { { 0, 10000000 }, { 0, 10000000 } };
	timer_settime(timer, 0, &every, 0);
	busy(5);
	puts("sent once with kill, then by a timer");
	printf("ticked %s\n", ticks > 2 ? "yes" : "no");
	return 0;
}
