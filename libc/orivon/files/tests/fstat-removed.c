// A folder held open while it is removed: fstat still answers, with no link left; its name and what was in it are gone.
// covers: f:stat
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

int main (void)
{
	mkdir("held", 0755);
	int fd = open("held", O_RDONLY | O_DIRECTORY);
	struct stat before, after;
	fstat(fd, &before);
	rmdir("held");
	int r = fstat(fd, &after);
	printf("fstat %d, a folder %d, links %d, same number %d\n", r, S_ISDIR(after.st_mode), (int)after.st_nlink, after.st_ino == before.st_ino);
	printf("by name: %s\n", stat("held", &after) && errno == ENOENT ? "ENOENT" : "other");
	printf("in it: %s\n", openat(fd, "x", O_RDONLY) < 0 && errno == ENOENT ? "ENOENT" : "other");
	close(fd);
	return 0;
}
