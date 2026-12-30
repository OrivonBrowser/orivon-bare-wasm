// covers: f:fstat
// Each open file that no folder holds has its own inode, as programs that compare input with output rely on.
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <netinet/in.h>
#include <unistd.h>

static int same(int a, int b) {
	struct stat x, y;
	return !fstat(a, &x) && !fstat(b, &y) && x.st_dev == y.st_dev && x.st_ino == y.st_ino;
}

static long long inode(int fd) {
	struct stat s;
	return fstat(fd, &s) ? -1 : (long long)s.st_ino;
}

int main(void) {
	int in_out[2], pipes[2], pair[2];
	printf("stdin and stdout are one file: %d\n", same(0, 1));
	printf("stdout and stderr have an inode: %d %d\n", inode(1) > 0, inode(2) > 0);
	int a = socket(AF_INET, SOCK_STREAM, 0), b = socket(AF_INET, SOCK_STREAM, 0);
	printf("two sockets are one file: %d\n", same(a, b));
	printf("a socket keeps its inode: %d\n", inode(a) == inode(a));
	printf("a socket and its dup are one file: %d\n", same(a, dup(a)));
	socketpair(AF_UNIX, SOCK_STREAM, 0, pair);
	printf("the ends of a socketpair are one file: %d\n", same(pair[0], pair[1]));
	pipe(pipes);
	pipe(in_out);
	printf("two pipes are one file: %d\n", same(pipes[0], in_out[0]));
	char path[64], name[64];
	snprintf(path, sizeof path, "/proc/self/fd/%d", a);
	ssize_t n = readlink(path, name, sizeof name - 1);
	name[n < 0 ? 0 : n] = 0;
	char expected[64];
	snprintf(expected, sizeof expected, "socket:[%lld]", inode(a));
	printf("/proc names a socket by its inode: %d\n", !strcmp(name, expected));
	return 0;
}
