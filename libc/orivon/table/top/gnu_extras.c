// glibc functions programs import that musl has none of.
#define _GNU_SOURCE
#include <errno.h>
#include <netdb.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "pthread_impl.h"

void *rawmemchr(const void *s, int c)
{
	return memchr(s, c, SIZE_MAX);
}

char *canonicalize_file_name(const char *path)
{
	return realpath(path, 0);
}

int rpmatch(const char *answer)
{
	return *answer == 'y' || *answer == 'Y' ? 1 : *answer == 'n' || *answer == 'N' ? 0 : -1;
}

// No netgroups are configured, as on a computer with no /etc/netgroup.
int innetgr(const char *netgroup, const char *host, const char *user, const char *domain)
{
	return 0;
}

int pthread_cond_clockwait(pthread_cond_t *restrict cond, pthread_mutex_t *restrict mutex, clockid_t clock,
	const struct timespec *restrict until)
{
	if (clock != CLOCK_REALTIME && clock != CLOCK_MONOTONIC) return EINVAL;
	if (until->tv_nsec < 0 || until->tv_nsec >= 1000000000L) return EINVAL;
	clockid_t own = cond->_c_clock;
	if (own == clock) return pthread_cond_timedwait(cond, mutex, until);
	// The same time left, on the clock the condition waits by.
	struct timespec now, then;
	clock_gettime(clock, &now);
	clock_gettime(own, &then);
	then.tv_sec += until->tv_sec - now.tv_sec;
	then.tv_nsec += until->tv_nsec - now.tv_nsec;
	if (then.tv_nsec < 0) { then.tv_nsec += 1000000000L; then.tv_sec--; }
	if (then.tv_nsec >= 1000000000L) { then.tv_nsec -= 1000000000L; then.tv_sec++; }
	return pthread_cond_timedwait(cond, mutex, &then);
}
