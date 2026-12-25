// abort.c <case>: how a program ends when it raises a signal on itself. abort.sh runs each case and reads the status and what was said.
#define _GNU_SOURCE
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static volatile int ran;

static void say(const char *what) { write(1, what, strlen(what)); }

/* Calls abort again the first time: it must run a second time, though SIGABRT is blocked while it runs. */
static void again(int sig) {
	if (++ran == 1) abort();
	say("handler ran twice\n");
	_exit(0);
}

static void once(int sig) { say("handler ran\n"); }

static void leave(int sig) { say("handler ran\n"); _exit(0); }

int main(int argc, char **argv) {
	const char *which = argc > 1 ? argv[1] : "";
	sigset_t abrt;
	sigemptyset(&abrt);
	sigaddset(&abrt, SIGABRT);
	if (!strcmp(which, "nested")) { signal(SIGABRT, again); abort(); }
	if (!strcmp(which, "blocked")) { signal(SIGABRT, leave); sigprocmask(SIG_BLOCK, &abrt, 0); abort(); }
	if (!strcmp(which, "returns")) { signal(SIGABRT, once); abort(); }
	if (!strcmp(which, "ignored")) { signal(SIGABRT, SIG_IGN); abort(); }
	if (!strcmp(which, "plain")) abort();
	if (!strcmp(which, "raise")) raise(SIGTERM);
	if (!strcmp(which, "kill")) kill(getpid(), SIGTERM);
	say("still running\n");
	return 1;
}
