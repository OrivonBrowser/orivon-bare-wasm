// link() of a symbolic link makes a second name of the link itself; linkat() with AT_SYMLINK_FOLLOW of its target.
// covers: f:chdir f:link f:linkat f:lstat
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void look(const char *path)
{
	struct stat st;
	char to[64];
	if (lstat(path, &st)) { printf("%s: missing %d\n", path, errno == ENOENT); return; }
	ssize_t n = readlink(path, to, sizeof to - 1);
	to[n < 0 ? 0 : n] = 0;
	printf("%s: link %d names %d %s\n", path, !!S_ISLNK(st.st_mode), (int)st.st_nlink, to);
}

static void run(const char *folder)
{
	struct stat a, b;
	printf("== %s\n", folder);
	mkdir(folder, 0755);
	if (chdir(folder)) return;
	unlink("f"); unlink("s"); unlink("h"); unlink("t"); unlink("d"); unlink("e");
	int fd = open("f", O_CREAT | O_WRONLY, 0644);
	write(fd, "x", 1);
	close(fd);
	symlink("f", "s");
	printf("link %d\n", link("s", "h"));
	look("s"); look("h"); look("f");
	lstat("s", &a); lstat("h", &b);
	printf("one node %d\n", a.st_ino == b.st_ino);
	printf("follow %d\n", linkat(AT_FDCWD, "s", AT_FDCWD, "t", AT_SYMLINK_FOLLOW));
	look("t"); look("f");
	symlink("nowhere", "d");
	printf("dangling %d\n", link("d", "e"));
	look("e");
	unlink("s");
	look("h");
	unlink("h");
}

int main(void)
{
	setvbuf(stdout, 0, _IONBF, 0);
	run("/tmp/linklink");
	run("/dev/shm/linklink");
	return 0;
}
