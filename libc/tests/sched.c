// Processors, priorities, thread ids and names.
#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <unistd.h>
#include "check.h"

static void *other(void *unused)
{
	char name[16] = "x";
	CHECK(gettid() != getpid(), "another thread has an id of its own");
	CHECK(prctl(PR_SET_NAME, "worker") == 0 && prctl(PR_GET_NAME, name) == 0 && strcmp(name, "worker") == 0, "its name");
	return 0;
}

int main(void)
{
	cpu_set_t set;
	CHECK(sched_getaffinity(0, sizeof(set), &set) == 0 && CPU_COUNT(&set) == sysconf(_SC_NPROCESSORS_ONLN) && CPU_ISSET(0, &set), "every processor");
	CHECK(sched_getaffinity(getpid() + 1000, sizeof(set), &set) == -1 && errno == ESRCH, "another process is unknown");
	CHECK(sched_getcpu() == 0, "the first processor it may run on");
	CHECK(sched_get_priority_max(SCHED_FIFO) == 99 && sched_get_priority_min(SCHED_FIFO) == 1 && sched_get_priority_max(SCHED_OTHER) == 0, "priority bounds");
	CHECK(sched_get_priority_max(77) == -1 && errno == EINVAL, "an unknown policy");
	CHECK(getpriority(PRIO_PROCESS, 0) == 0 && setpriority(PRIO_PROCESS, 0, 40) == 0 && getpriority(PRIO_PROCESS, getpid()) == 19, "niceness is kept");
	CHECK(gettid() == getpid(), "the first thread's id is the process's");
	char name[16] = "x";
	CHECK(prctl(PR_SET_NAME, "a-very-long-name-of-a-thread") == 0 && prctl(PR_GET_NAME, name) == 0 && strcmp(name, "a-very-long-nam") == 0, "a name is cut to 15 bytes");
	CHECK(prctl(123456) == -1 && errno == EINVAL, "an unknown request is refused");
	pthread_t thread;
	CHECK(pthread_create(&thread, 0, other, 0) == 0 && pthread_join(thread, 0) == 0, "a thread");
	CHECK(prctl(PR_GET_NAME, name) == 0 && strcmp(name, "a-very-long-nam") == 0, "which keeps its name to itself");
	DONE();
}
