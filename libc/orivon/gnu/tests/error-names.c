// The names and texts of errors and signals, TEMP_FAILURE_RETRY, strndupa, memfrob, strfry, the widths of types.
#define _GNU_SOURCE
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>

static const char *or(const char *s) { return s ? s : "(null)"; }

static int fails;
static ssize_t broken(void)
{
	errno = fails ? EINTR : EBADF;
	return fails-- ? -1 : 3;
}

static int compare(const void *a, const void *b) { return *(char *)a - *(char *)b; }

int main(void)
{
	static const int errors[] = { EPERM, ENOENT, ESRCH, EINTR, EIO, ENXIO, E2BIG, ENOEXEC, EBADF, ECHILD, EAGAIN, EWOULDBLOCK, ENOMEM, EACCES,
		EFAULT, ENOTBLK, EBUSY, EEXIST, EXDEV, ENODEV, ENOTDIR, EISDIR, EINVAL, ENFILE, EMFILE, ENOTTY, ETXTBSY, EFBIG, ENOSPC, ESPIPE,
		EROFS, EMLINK, EPIPE, EDOM, ERANGE, EDEADLK, ENAMETOOLONG, ENOLCK, ENOSYS, ENOTEMPTY, ELOOP, ENOMSG, EIDRM, ENODATA, ETIME,
		EPROTO, EBADMSG, EOVERFLOW, EILSEQ, EUSERS, ENOTSOCK, EDESTADDRREQ, EMSGSIZE, EPROTOTYPE, ENOPROTOOPT, EPROTONOSUPPORT,
		ESOCKTNOSUPPORT, ENOTSUP, EOPNOTSUPP, EPFNOSUPPORT, EAFNOSUPPORT, EADDRINUSE, EADDRNOTAVAIL, ENETDOWN, ENETUNREACH,
		ENETRESET, ECONNABORTED, ECONNRESET, ENOBUFS, EISCONN, ENOTCONN, ESHUTDOWN, ETIMEDOUT, ECONNREFUSED, EHOSTDOWN,
		EHOSTUNREACH, EALREADY, EINPROGRESS, ESTALE, EDQUOT, ENOMEDIUM, ECANCELED, EOWNERDEAD, ENOTRECOVERABLE, 0, -1, -2, 4000 };
	for (int i = 0; i < (int)(sizeof errors / sizeof *errors); i++) printf("%s%c", or(strerrorname_np(errors[i])), i % 10 == 9 ? '\n' : ' ');
	printf("\n");
	for (int e = 0; e < 200; e++) if (!strerrorname_np(e) != !strerrordesc_np(e)) printf("%d has only one of the two\n", e);
	printf("%s; %s; %s; %s\n", strerrordesc_np(0), strerrordesc_np(ENOENT), strerrordesc_np(EPERM), or(strerrordesc_np(4000)));
	for (int s = -1; s < 70; s++) printf("%d %s%c", s, or(sigabbrev_np(s)), s % 8 ? ' ' : '\n');
	printf("\n");
	printf("%s; %s; %s; %s\n", sigdescr_np(SIGHUP), sigdescr_np(SIGINT), sigdescr_np(SIGKILL), or(sigdescr_np(SIGRTMIN)));
	fails = 5;
	long r = TEMP_FAILURE_RETRY(broken());
	printf("retried %ld left %d\n", r, fails);
	errno = 0;
	r = TEMP_FAILURE_RETRY(write(-1, "", 1));
	printf("other errors pass %ld %s\n", r, strerrorname_np(errno));
	const char *text = "hello, world";
	printf("strndupa %s %s [%s]\n", strndupa(text, 5), strndupa(text, 100), strndupa(text, 0));
	char b[16] = "abc";
	printf("memfrob %s", (char *)memfrob(b, 3));
	printf(" %s\n", (char *)memfrob(b, 3));
	char letters[] = "abcdefghijklmnopqrstuvwxyz";
	int moved = 0;
	for (int i = 0; i < 20; i++) moved |= strcmp(strfry(letters), "abcdefghijklmnopqrstuvwxyz");
	qsort(letters, 26, 1, compare);
	printf("strfry moved %d, holds %s\n", !!moved, letters);
	printf("%d %d %d %d %d %d %d %d\n", CHAR_WIDTH == CHAR_BIT, SCHAR_WIDTH, USHRT_WIDTH, INT_WIDTH, LONG_WIDTH == (int)sizeof(long) * 8, ULLONG_WIDTH, BOOL_WIDTH, BOOL_MAX);
	printf("%d %d %d %d %d\n", INT8_WIDTH, UINT64_WIDTH, SIZE_WIDTH == (int)sizeof(size_t) * 8, INTPTR_WIDTH == (int)sizeof(void *) * 8, INTMAX_WIDTH);
#if INT_WIDTH != 32 || !defined PTRDIFF_WIDTH
#error the widths are for the preprocessor too
#endif
	printf("%d %d %d\n", LONG_LONG_MAX == LLONG_MAX, LONG_LONG_MIN == LLONG_MIN, ULONG_LONG_MAX == ULLONG_MAX);
	error_t error = EDEADLOCK;
	printf("%s %s\n", strerrorname_np(error), strerrorname_np(EDEADLK));
	return 0;
}
