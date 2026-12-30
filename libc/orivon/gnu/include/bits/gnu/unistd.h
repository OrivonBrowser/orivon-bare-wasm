/* What glibc's <unistd.h> has beyond musl's. */
#ifdef _GNU_SOURCE
int group_member(gid_t);
int execveat(int, const char *, char *const [], char *const [], int);
#ifndef TEMP_FAILURE_RETRY
#define TEMP_FAILURE_RETRY(expression) (__extension__({ long int __answer; \
	do __answer = (long int)(expression); while (__answer == -1L && errno == EINTR); __answer; }))
#endif
#endif
#if defined(_GNU_SOURCE) || defined(_BSD_SOURCE)
char *getwd(char *) __attribute__((__deprecated__));
#endif
