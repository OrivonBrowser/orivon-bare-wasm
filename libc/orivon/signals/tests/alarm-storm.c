// build: fork
// flags: -O2
// limit: 120
// A handled interval timer never ends the program, whatever it is doing when the signal comes: computing, calling the
// host, blocking and unblocking, changing the handler for the same one, stopping and arming the timer, forking, spawning,
// running a vfork child and with other threads running.
// covers: f:posix_spawn f:setitimer f:sigaction
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;

static volatile sig_atomic_t ticks;
static void on_alarm(int sig) { ticks++; }

static void arm(long us) {
	struct itimerval it = { .it_interval = { 0, us }, .it_value = { 0, us } };
	if (setitimer(ITIMER_REAL, &it, 0)) { perror("setitimer"); exit(2); }
}
static void handle(void (*handler)(int), int flags) {
	struct sigaction sa;
	memset(&sa, 0, sizeof sa);
	sa.sa_handler = handler;
	sa.sa_flags = flags;
	sigemptyset(&sa.sa_mask);
	sigaddset(&sa.sa_mask, SIGALRM);
	if (sigaction(SIGALRM, &sa, 0)) { perror("sigaction"); exit(2); }
}
static volatile unsigned sink;
static void compute(int rounds) {
	for (int i = 0; i < rounds; i++) {
		unsigned x = i;
		for (int j = 0; j < 20000; j++) x = x * 1103515245 + 12345;
		sink += x;
	}
}
static void calls(int rounds) {
	for (int i = 0; i < rounds; i++) { getpid(); sink += (unsigned)getppid(); write(1, "", 0); }
}
static void masks(int rounds) {
	sigset_t one, old;
	sigemptyset(&one);
	sigaddset(&one, SIGALRM);
	for (int i = 0; i < rounds; i++) {
		sigprocmask(SIG_BLOCK, &one, &old);
		compute(1);
		sigprocmask(SIG_SETMASK, &old, 0);
	}
}
static void again(int rounds) {
	for (int i = 0; i < rounds; i++) {
		handle(on_alarm, i & 1 ? SA_RESTART : 0);
		signal(SIGALRM, on_alarm);
		if (i % 7 == 0) { arm(0); arm(5000); }
	}
}
static void reap(pid_t pid) {
	int status;
	while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
	if (!WIFEXITED(status) || WEXITSTATUS(status)) printf("child ended %d\n", status);
}
static void forks(int rounds) {
	for (int i = 0; i < rounds; i++) {
		pid_t pid = fork();
		if (!pid) { compute(20); _exit(0); }
		reap(pid);
	}
}
static void vforks(int rounds, const char *self) {
	for (int i = 0; i < rounds; i++) {
		pid_t pid = vfork();
		if (!pid) {
			signal(SIGALRM, SIG_DFL);
			execl(self, self, "child", (char *)0);
			_exit(9);
		}
		reap(pid);
		compute(5);
	}
}
static void spawns(int rounds, const char *self) {
	for (int i = 0; i < rounds; i++) {
		char *args[] = { (char *)self, "child", 0 };
		pid_t pid;
		if (posix_spawn(&pid, self, 0, 0, args, environ)) { puts("no spawn"); exit(2); }
		reap(pid);
		compute(5);
	}
}
static volatile int stop;
static void *worker(void *how) {
	while (!stop) { if (how) calls(50); else compute(5); }
	return 0;
}
int main(int argc, char **argv) {
	if (argc > 1 && !strcmp(argv[1], "child")) return 0;
	setvbuf(stdout, 0, _IOLBF, 0);
	handle(on_alarm, SA_RESTART);
	arm(5000);
	compute(3000); puts("computed");
	calls(20000); puts("called");
	masks(300); puts("masked");
	again(2000); puts("set again");
	forks(10); puts("forked");
	vforks(10, "/proc/self/exe"); puts("vforked");
	spawns(10, "/proc/self/exe"); puts("spawned");
	pthread_t t[3];
	for (int i = 0; i < 3; i++) pthread_create(&t[i], 0, worker, i ? (void *)1 : 0);
	compute(1500); masks(100); again(500); forks(3); vforks(3, "/proc/self/exe");
	stop = 1;
	for (int i = 0; i < 3; i++) pthread_join(t[i], 0);
	puts("with threads");
	for (int i = 0; i < 200; i++) { pthread_t one; pthread_create(&one, 0, worker, 0); pthread_join(one, 0); }
	puts("threads came and went");
	printf("alive, ticked %s\n", ticks > 20 ? "often" : "rarely");
	return 0;
}
