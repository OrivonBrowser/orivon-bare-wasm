// A file whose times are set to now (touch, utime, utimensat) has one instant as its access, modification and change
// times, as on Linux: find -cnewer and its like compare them.
// covers: f:utimensat f:futimens f:utime f:utimes
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>
#include <utime.h>

static int same (struct timespec a, struct timespec b) { return a.tv_sec == b.tv_sec && a.tv_nsec == b.tv_nsec; }

static void show (const char *what, const char *path)
{
	struct stat s;
	if (stat(path, &s) != 0) { perror(what); return; }
	printf("%s: atime=mtime %d, ctime=mtime %d\n", what, same(s.st_atim, s.st_mtim), same(s.st_ctim, s.st_mtim));
}

int main (void)
{
	int failures = 0;
	for (int round = 0; round < 20; round++) {
		struct stat s;
		int fd = open("f", O_CREAT | O_WRONLY, 0666);
		write(fd, "x", 1);
		if (round & 1) futimens(fd, NULL);
		close(fd);
		if (!(round & 1)) utimensat(AT_FDCWD, "f", NULL, 0);
		stat("f", &s);
		if (!same(s.st_ctim, s.st_mtim) || !same(s.st_atim, s.st_mtim)) failures++;
		usleep(1500);
	}
	printf("touched 20 times, unequal %d times\n", failures);
	utimensat(AT_FDCWD, "f", NULL, 0); show("utimensat", "f");
	utime("f", NULL); show("utime", "f");
	utimes("f", NULL); show("utimes", "f");
	int fd = open("g", O_CREAT | O_WRONLY, 0666);
	futimens(fd, NULL); close(fd); show("a new file, futimens", "g");
	unlink("f"); unlink("g");
	return 0;
}
