// Memory advice and locks, what cannot be known of the machine, sys/sysmacros.h and O_DIRECT.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/sysinfo.h>
#include <sys/sysmacros.h>
#include <unistd.h>
#include "check.h"

int main(void)
{
	// Advice is for whole pages: Linux refuses an address inside one.
	static __attribute__((aligned(65536))) char page[65536];
	CHECK(madvise(page, sizeof(page), MADV_WILLNEED) == 0 && posix_madvise(page, sizeof(page), POSIX_MADV_SEQUENTIAL) == 0, "advice is taken");
	CHECK(mlock(page, sizeof(page)) == 0 && munlock(page, sizeof(page)) == 0, "so are locks");
	struct sysinfo info;
	double load[3];
	CHECK(sysinfo(&info) == 0 && info.totalram > 0 && getloadavg(load, 3) == 3, "memory and load are known");
	CHECK(major(makedev(8, 1)) == 8 && minor(makedev(8, 1)) == 1, "major and minor");
	int fd = open("direct", O_CREAT | O_RDWR | O_DIRECT, 0644);
	CHECK(fd >= 0 && write(fd, "x", 1) == 1, "O_DIRECT is taken");
	unlink("direct");
	DONE();
}
