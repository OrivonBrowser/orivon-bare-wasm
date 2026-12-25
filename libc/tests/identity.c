// getgroups, getpeereid and dladdr, which need nothing of the host.
#define _GNU_SOURCE
#include <fcntl.h>
#include <dlfcn.h>
#include <errno.h>
#include <sys/socket.h>
#include <unistd.h>
#include "check.h"

int main(void)
{
	gid_t groups[4];
	CHECK(getgroups(0, 0) == 1 && getgroups(4, groups) == 1 && groups[0] == getgid(), "only the user's own group, which Linux lists too");
	int pair[2];
	uid_t user = 1234;
	gid_t group = 1234;
	CHECK(socketpair(AF_UNIX, SOCK_STREAM, 0, pair) == 0, "a pair of sockets");
	CHECK(getpeereid(pair[0], &user, &group) == 0 && user == geteuid() && group == getegid(), "getpeereid is the program's own user");
	// A file of its own: what the host says the standard descriptors are is its own matter.
	int file = open("f", O_CREAT | O_RDWR, 0644);
	CHECK(file >= 0 && getpeereid(file, &user, &group) == -1 && errno == ENOTSOCK, "not a socket");
	Dl_info info;
	CHECK(dladdr((void *)main, &info) != 0 && info.dli_fname && info.dli_fbase, "dladdr names the program");
	DONE();
}
