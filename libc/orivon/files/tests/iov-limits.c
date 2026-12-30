// How many buffers and how many bytes readv, writev and their relatives take.
// covers: f:preadv f:preadv2 f:pwritev f:pwritev2 f:readv f:sendmsg f:sysconf f:writev
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/uio.h>
#include <unistd.h>

static const char *name (long r)
{
	if (r >= 0) { static char n[24]; snprintf(n, sizeof n, "%ld", r); return n; }
	return errno == EINVAL ? "EINVAL" : errno == EBADF ? "EBADF" : errno == EFAULT ? "EFAULT" : errno == EMSGSIZE ? "EMSGSIZE" : errno == ESPIPE ? "ESPIPE" : "other";
}
static struct iovec many[1025];
static char buf[64];

int main (void)
{
	printf("IOV_MAX %ld, sysconf %ld\n", (long)IOV_MAX, sysconf(_SC_IOV_MAX));
	int fd = open("iov.tmp", O_RDWR | O_CREAT | O_TRUNC, 0600);
	for (int i = 0; i < 1025; i++) many[i] = (struct iovec){ buf, 0 };
	many[0].iov_len = 3;
	struct iovec neg[2] = { { buf, (size_t)-1 }, { buf, 4 } };
	struct iovec sum[2] = { { buf, SSIZE_MAX }, { buf, 2 } };
	struct iovec late[2] = { { buf, 4 }, { buf, (size_t)-1 } };
	struct iovec ok[2] = { { buf, 3 }, { buf, 2 } };
	int counts[] = { 0, 1024, 1025, -1 };
	for (int i = 0; i < 4; i++) {
		int n = counts[i];
		printf("count %d:", n);
		printf(" writev %s", name(writev(fd, many, n)));
		printf(" readv %s", name(readv(fd, many, n)));
		printf(" pwritev %s", name(pwritev(fd, many, n, 0)));
		printf(" preadv %s", name(preadv(fd, many, n, 0)));
		printf(" pwritev2 %s", name(pwritev2(fd, many, n, 0, 0)));
		printf(" preadv2 %s\n", name(preadv2(fd, many, n, 0, 0)));
	}
	struct iovec *bad[] = { neg, sum, late };
	const char *what[] = { "a negative length", "a sum past SSIZE_MAX", "a negative second length" };
	for (int i = 0; i < 3; i++) {
		printf("%s:", what[i]);
		printf(" writev %s", name(writev(fd, bad[i], 2)));
		printf(" readv %s", name(readv(fd, bad[i], 2)));
		printf(" pwritev %s", name(pwritev(fd, bad[i], 2, 0)));
		printf(" preadv %s\n", name(preadv(fd, bad[i], 2, 0)));
	}
	printf("offset -1: pwritev %s", name(pwritev(fd, ok, 2, -1)));
	printf(" preadv %s\n", name(preadv(fd, ok, 2, -1)));
	printf("closed: writev %s", name(writev(99, ok, 2)));
	printf(" readv %s\n", name(readv(99, neg, 2)));
	printf("still writes: %s\n", name(writev(fd, ok, 2)));

	int s[2];
	socketpair(AF_UNIX, SOCK_STREAM, 0, s);
	struct msghdr m = { .msg_iov = many, .msg_iovlen = 1025 };
	printf("sendmsg 1025: %s", name(sendmsg(s[0], &m, 0)));
	printf(" recvmsg 1025: %s\n", name(recvmsg(s[1], &m, MSG_DONTWAIT)));
	printf("sendmsg negative: ");
	struct msghdr n = { .msg_iov = neg, .msg_iovlen = 2 };
	printf("%s\n", name(sendmsg(s[0], &n, 0)));
	int p[2];
	pipe(p);
	printf("pipe writev 1025: %s", name(writev(p[1], many, 1025)));
	printf(" negative: %s", name(writev(p[1], neg, 2)));
	printf(" vmsplice negative: %s\n", name(vmsplice(p[1], neg, 2, 0)));
	struct iovec none = { 0, 4 };
	printf("no buffer: writev %s", name(writev(fd, &none, 1)));
	lseek(fd, 0, SEEK_SET);
	printf(" readv %s\n", name(readv(fd, &none, 1)));
	int only = open("iov.tmp", O_WRONLY);
	printf("write only: readv %s", name(readv(only, ok, 2)));
	printf(" pread %s", name(pread(only, buf, 4, 0)));
	printf(" preadv %s\n", name(preadv(only, ok, 2, 0)));
	unlink("iov.tmp");
	return 0;
}
