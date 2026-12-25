// The calls that go to the host through orivon_32v1.syscall: locks, statfs, holes, renameat2, extended attributes.
// Each is held to what Linux means by it. A host without the door ends
// the program at its first such call.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/statfs.h>
#include <sys/syscall.h>
#include <sys/vfs.h>
#include <sys/xattr.h>
#include <unistd.h>
#include "check.h"

_Static_assert(sizeof(struct flock) == 32 && offsetof(struct flock, l_start) == 8 && offsetof(struct flock, l_len) == 16 && offsetof(struct flock, l_pid) == 24, "struct flock");
_Static_assert(F_GETLK != F_DUPFD && F_SETLK != F_DUPFD_CLOEXEC && F_SETLKW != F_DUPFD, "commands of their own");


int main(void)
{
	int fd = open("f", O_CREAT | O_RDWR | O_TRUNC, 0644), other = open("f", O_RDWR);
	CHECK(fd >= 0 && other >= 0 && write(fd, "0123456789abcdef", 16) == 16, "a file");

	struct flock lock = { .l_type = F_WRLCK, .l_whence = SEEK_SET, .l_len = 4 };
	CHECK(fcntl(fd, F_SETLK, &lock) == 0, "fcntl F_SETLK");
	CHECK(fcntl(fd, F_GETLK, &lock) == 0 && lock.l_type == F_UNLCK, "fcntl F_GETLK: a process's own lock is in nobody's way");
	lock.l_type = F_UNLCK;
	CHECK(fcntl(fd, F_SETLK, &lock) == 0, "fcntl unlocks");
	CHECK(flock(fd, LOCK_EX | LOCK_NB) == 0, "flock");
	CHECK(flock(other, LOCK_EX | LOCK_NB) == -1 && errno == EWOULDBLOCK, "a second open file cannot lock");
	CHECK(flock(fd, LOCK_UN) == 0 && flock(other, LOCK_EX | LOCK_NB) == 0 && flock(other, LOCK_UN) == 0, "until the first lets go");
	CHECK(lockf(fd, F_TLOCK, 0) == 0 && lockf(fd, F_ULOCK, 0) == 0, "lockf");

	struct statfs fs = {0};
	CHECK(statfs(".", &fs) == 0 && fs.f_bsize > 0 && fs.f_blocks > 0 && fs.f_namelen == 255, "statfs");
	CHECK(statfs("not-there", &fs) == -1 && errno == ENOENT, "statfs of nothing");
	memset(&fs, 0, sizeof(fs));
	CHECK(fstatfs(fd, &fs) == 0 && fs.f_bsize > 0, "fstatfs");

	CHECK(fallocate(fd, 0, 0, 32) == 0 && lseek(fd, 0, SEEK_END) == 32, "fallocate without a mode needs no host call");
	CHECK(fallocate(fd, FALLOC_FL_PUNCH_HOLE | FALLOC_FL_KEEP_SIZE, 2, 4) == 0, "punch a hole");
	char read_back[8];
	CHECK(pread(fd, read_back, 8, 0) == 8 && memcmp(read_back, "01\0\0\0\0" "67", 8) == 0, "the hole reads as zeros");
	CHECK(lseek(fd, 0, SEEK_END) == 32, "and the size stays");

	CHECK(renameat2(AT_FDCWD, "f", AT_FDCWD, "g", 0) == 0 && access("g", F_OK) == 0, "renameat2 without a flag needs no host call");
	CHECK(close(open("f", O_CREAT | O_WRONLY, 0644)) == 0, "another file");
	CHECK(renameat2(AT_FDCWD, "g", AT_FDCWD, "f", RENAME_NOREPLACE) == -1 && errno == EEXIST && access("g", F_OK) == 0, "RENAME_NOREPLACE keeps what is there");
	CHECK(renameat2(AT_FDCWD, "g", AT_FDCWD, "n", RENAME_NOREPLACE) == 0 && access("n", F_OK) == 0 && access("g", F_OK) == -1, "and takes a free name");
	CHECK(renameat2(AT_FDCWD, "n", AT_FDCWD, "g", 0) == 0, "back");

	char value[8] = {0};
	CHECK(setxattr("f", "user.a", "one", 3, XATTR_CREATE) == 0, "setxattr");
	CHECK(getxattr("f", "user.a", value, sizeof(value)) == 3 && !memcmp(value, "one", 3), "getxattr");
	CHECK(listxattr("f", value, sizeof(value)) == 7 && flistxattr(fd, value, sizeof(value)) == 0, "listxattr lists the file's own");
	CHECK(fremovexattr(fd, "user.a") == -1 && errno == ENODATA, "fremovexattr");
	CHECK(getxattr("not-there", "user.a", value, sizeof(value)) == -1 && errno == ENOENT, "getxattr of nothing");
	CHECK(syscall(SYS_renameat2, AT_FDCWD, "f", AT_FDCWD, "h", 0) == 0 && access("h", F_OK) == 0, "syscall renameat2");
	CHECK(syscall(SYS_fstatfs, fd, &fs) == 0, "syscall fstatfs");
	CHECK(syscall(SYS_fallocate, fd, FALLOC_FL_PUNCH_HOLE | FALLOC_FL_KEEP_SIZE, (off_t)0, (off_t)1) == 0, "syscall fallocate");
	CHECK(syscall(100000) == -1 && errno == ENOSYS, "a number with no meaning");
	unlink("h");
	unlink("g");
	DONE();
}
