// syscall() with a number whose argument holds O_NONBLOCK, as event loops and language runtimes call them.
// covers: f:syscall
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <mqueue.h>
#include <stdio.h>
#include <sys/syscall.h>
#include <unistd.h>

int main(void) {
	int fd = syscall(SYS_pidfd_open, getpid(), O_NONBLOCK /* PIDFD_NONBLOCK */);
	printf("pidfd_open %d, non-blocking %d\n", fd >= 0, fd >= 0 && (fcntl(fd, F_GETFL) & O_NONBLOCK) != 0);
	int bad = syscall(SYS_pidfd_open, getpid(), 1);
	printf("pidfd_open with another flag %d, EINVAL %d\n", bad, errno == EINVAL);

	struct mq_attr want = { .mq_maxmsg = 4, .mq_msgsize = 64 }, set = { .mq_flags = O_NONBLOCK }, got = { 0 };
	mq_unlink("/orivon-syscall-nonblock");
	mqd_t queue = mq_open("/orivon-syscall-nonblock", O_CREAT | O_RDWR, 0600, &want);
	printf("queue %d\n", queue != (mqd_t)-1);
	printf("set %ld, old flags %ld\n", syscall(SYS_mq_getsetattr, queue, &set, &got), got.mq_flags);
	long r = syscall(SYS_mq_getsetattr, queue, (void *)0, &got);
	printf("get %ld, non-blocking %d, messages of %ld\n", r, got.mq_flags == O_NONBLOCK, got.mq_msgsize);
	char room[64];
	r = mq_receive(queue, room, sizeof room, 0);
	printf("receive %ld, EAGAIN %d\n", r, errno == EAGAIN);
	set.mq_flags = O_APPEND;
	r = syscall(SYS_mq_getsetattr, queue, &set, (void *)0);
	printf("another flag %ld, EINVAL %d\n", r, errno == EINVAL);
	mq_close(queue);
	mq_unlink("/orivon-syscall-nonblock");
	return 0;
}
