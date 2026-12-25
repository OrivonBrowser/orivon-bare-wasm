#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include "check.h"

int main(void)
{
	pid_t r;
#ifndef NO_FORK
	int status = -1;
	pid_t child = fork();
	if (child == 0)
		_exit(setsid() == getpid() ? 0 : 1);
	CHECK(child > 0 && waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0, "setsid in a forked child");
#endif
	// The first program leads its group, as one a shell started does.
	CHECK(getpgrp() == getpid(), "the first program leads its group");
	errno = 0;
	r = setsid();
	CHECK(r == -1 && errno == EPERM, "a leader gets EPERM");
	DONE();
}
