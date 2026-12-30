// Programs past what a tab can hold: each is started or refused with EAGAIN or ENOMEM, and once they are gone the next one starts.
// limit: 300
// covers: f:posix_spawn f:waitpid f:pthread_create f:malloc
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;
static char *self;

static void *wait_a_little(void *arg) { usleep(20000); return arg; }
static void *wait_long(void *arg) { pause(); return arg; }

static int refused(int error) { return error == EAGAIN || error == ENOMEM; }

static int start(const char *what, pid_t *pid)
{
	char *args[] = {self, (char *)what, 0};
	return posix_spawn(pid, self, 0, 0, args, environ);
}

int main(int argc, char **argv)
{
	self = "/proc/self/exe";
	if (argc > 1 && !strcmp(argv[1], "idle")) {
		char *held = malloc(70 << 20);
		if (!held) return 3;
		*(volatile char *)held = 1;
		pause();
	}
	if (argc > 1 && !strcmp(argv[1], "threads")) {
		pthread_t threads[16];
		int made = 0;
		for (int i = 0; i < 16; i++) made += !pthread_create(&threads[made], 0, wait_a_little, 0);
		for (int i = 0; i < made; i++) pthread_join(threads[i], 0);
		return made == 16 ? 0 : 4;
	}
	if (argc > 1) return 0;
	setvbuf(stdout, 0, _IONBF, 0);

	pid_t pids[60];
	int up = 0, wrong = 0, status;
	for (int i = 0; i < 60; i++) {
		int error = start("idle", &pids[up]);
		if (!error) up++; else if (!refused(error)) wrong++;
	}
	sleep(2);
	int short_of = 0;
	for (int i = 0; i < up; i++) {
		pid_t gone = waitpid(pids[i], &status, WNOHANG);
		if (gone == 0) { kill(pids[i], SIGKILL); waitpid(pids[i], &status, 0); if (!WIFSIGNALED(status)) wrong++; }
		else if (!WIFEXITED(status) || WEXITSTATUS(status) != 3) wrong++; else short_of++;
	}
	printf("60 idle programs of 70 MB: %s\n", up - short_of >= 20 && !wrong ? "each ran or was refused" : "wrong");
	int error = start("next", &pids[0]);
	if (!error) waitpid(pids[0], &status, 0);
	printf("the next one: %s\n", error ? strerror(error) : status ? "failed" : "ran");

	int right = 0;
	for (int i = 0; i < 200; i++) {
		if (start("threads", &pids[0])) continue;
		waitpid(pids[0], &status, 0);
		right += WIFEXITED(status) && WEXITSTATUS(status) == 0;
	}
	printf("%d of 200 programs with 16 threads\n", right);

	static pthread_t threads[1500];
	int made = 0;
	pthread_attr_t small;
	pthread_attr_init(&small);
	pthread_attr_setstacksize(&small, 65536);
	for (; made < 1500; made++) if ((error = pthread_create(&threads[made], &small, wait_long, 0))) break;
	printf("1500 threads: %s\n", made == 1500 || (made >= 100 && error == EAGAIN) ? "each ran or was refused" : "wrong");
	fflush(stdout);
	_exit(0);
}
