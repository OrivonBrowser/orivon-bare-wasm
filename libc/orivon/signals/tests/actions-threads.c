// build: fork
// flags: -O2
// limit: 120
// An action a thread installs is the process's own at once: while another thread installs others, and after a vfork that
// made no child, the signal runs the handler and does not take the default action.
// covers: f:close f:pipe
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile sig_atomic_t heard;
static void on_signal(int sig) { heard++; }
static volatile int stop;
static pthread_barrier_t start;

static void *other(void *u) {
	for (int i = 0; !stop; i++) signal(SIGUSR2, i & 1 ? on_signal : SIG_IGN);
	return 0;
}
static void *install(void *u) {
	pthread_barrier_wait(&start);
	signal(SIGHUP, on_signal);
	return 0;
}
static int raised(int sig) {
	int before = heard;
	kill(getpid(), sig);
	while (heard == before) usleep(100);
	return 1;
}
int main(void) {
	setvbuf(stdout, 0, _IOLBF, 0);
	pthread_t t;
	pthread_create(&t, 0, other, 0);
	for (int i = 0; i < 2000; i++) {
		signal(SIGUSR1, SIG_DFL);
		signal(SIGUSR1, on_signal);
		raised(SIGUSR1);
	}
	stop = 1;
	pthread_join(t, 0);
	puts("installed beside another thread");

	// Children that stay, until no more can be made, so that a vfork fails (Linux has room, and its child leaves).
	int hold[2];
	if (pipe(hold)) return 1;
	pid_t made[80];
	int n = 0;
	for (; n < 80; n++) {
		made[n] = fork();
		if (!made[n]) { char c; close(hold[1]); read(hold[0], &c, 1); _exit(0); }
		if (made[n] < 0) break;
	}
	pid_t v = vfork();
	if (!v) _exit(0);
	if (v > 0) waitpid(v, 0, 0);
	close(hold[1]);
	for (int i = 0; i < n; i++) waitpid(made[i], 0, 0);
	pthread_barrier_init(&start, 0, 2);
	pthread_create(&t, 0, install, 0);
	pthread_barrier_wait(&start);
	pthread_join(t, 0);
	raised(SIGHUP);
	puts("installed after a full family");
	return 0;
}
