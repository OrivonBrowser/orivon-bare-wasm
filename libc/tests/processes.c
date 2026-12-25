// Signal and process calls set errno and answer -1; they do not hand back a bare errno number.
#define _GNU_SOURCE
#include <errno.h>
#include <signal.h>
#include <sys/epoll.h>
#include <sys/wait.h>
#include <unistd.h>
#include "check.h"

int main(void)
{
	errno = 0;
	CHECK(kill(424242, 0) == -1 && errno == ESRCH, "kill of a process that is not there: ESRCH");
	// Whether a group is there is the host's answer, so only what the library itself refuses is checked here.
	errno = 0;
	CHECK(killpg(-1, 0) == -1 && errno == EINVAL, "killpg of a negative group: EINVAL");
	CHECK(kill(getpid(), 0) == 0, "kill(own, 0)");
	errno = 0;
	CHECK(raise(1000) != 0 && errno == EINVAL, "raise of no signal: EINVAL");
	int status;
	errno = 0;
	CHECK(waitpid(-1, &status, 0) == -1 && errno == ECHILD, "waitpid with no child: ECHILD");
	errno = 0;
	CHECK(waitpid(424242, &status, WNOHANG) == -1 && errno == ECHILD, "waitpid of no child: ECHILD");
	int poll = epoll_create1(0);
	errno = 0;
	CHECK(poll >= 0 && epoll_ctl(poll, EPOLL_CTL_DEL, 424242, 0) == -1 && errno != 0, "epoll_ctl of no descriptor: -1 and errno");
	CHECK(getpgid(getpid()) == getpgrp() && setpgid(getpid(), getpgrp()) == 0, "a program's own process id names itself");
	errno = 0;
	CHECK(getpgid(424242) == -1 && errno == ESRCH, "getpgid of no process: ESRCH");
	DONE();
}
