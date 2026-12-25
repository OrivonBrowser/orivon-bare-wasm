// statvfs and fstatvfs are what statfs answers, in their own structure.
#include <errno.h>
#include <fcntl.h>
#include <sys/statfs.h>
#include <sys/statvfs.h>
#include <unistd.h>
#include "check.h"

int main(void)
{
	struct statvfs v;
	struct statfs f;
	int fd = open("f", O_CREAT | O_RDWR, 0644);
	CHECK(statfs(".", &f) == 0, "statfs");
	CHECK(statvfs(".", &v) == 0 && v.f_bsize == f.f_bsize && v.f_blocks == f.f_blocks && v.f_bavail == f.f_bavail && v.f_namemax == f.f_namelen, "statvfs agrees with statfs");
	CHECK(fstatvfs(fd, &v) == 0 && v.f_bsize > 0 && v.f_frsize > 0, "fstatvfs");
	CHECK(statvfs("not-there", &v) == -1 && errno == ENOENT, "statvfs of nothing");
	unlink("f");
	DONE();
}
