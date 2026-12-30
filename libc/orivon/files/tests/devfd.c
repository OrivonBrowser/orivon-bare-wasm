// /dev/fd and the three standard names are links into /proc/self/fd, whose entries are links too: a walk of the tree
// does not go into them, and what a program opens through them is the descriptor.
// covers: f:lstat f:open f:readdir f:stat
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <ftw.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static const char *why(int e)
{
	return !e ? "0" : e == ENOENT ? "ENOENT" : e == ELOOP ? "ELOOP" : e == EEXIST ? "EEXIST" : "other";
}

static void look(const char *path)
{
	struct stat st;
	char to[64];
	ssize_t n = readlink(path, to, sizeof to - 1);
	to[n < 0 ? 0 : n] = 0;
	if (lstat(path, &st)) { printf("%s: %s\n", path, why(errno)); return; }
	// The target of a /proc/self/fd entry holds numbers of this run.
	if (strncmp(path, "/dev/fd/", 8) == 0 || strncmp(path, "/proc/", 6) == 0) to[0] = 0;
	printf("%s: link %d readlink %s", path, S_ISLNK(st.st_mode), n < 0 ? "no" : to);
	if (strncmp(path, "/dev/std", 8) == 0) printf("\n");
	else if (stat(path, &st)) printf(" stat %s\n", why(errno));
	else printf(" stat dir %d chr %d reg %d fifo %d\n", !!S_ISDIR(st.st_mode), !!S_ISCHR(st.st_mode), !!S_ISREG(st.st_mode), !!S_ISFIFO(st.st_mode));
}

static int inside, links;
static int visit(const char *path, const struct stat *st, int type, struct FTW *at)
{
	(void)st; (void)at;
	if (strncmp(path, "/dev/fd/", 8) == 0) inside++;
	if (type == FTW_SL && (strcmp(path, "/dev/fd") == 0 || strcmp(path, "/dev/stdin") == 0 || strcmp(path, "/dev/stdout") == 0 || strcmp(path, "/dev/stderr") == 0)) links++;
	return 0;
}

int main(void)
{
	int fd = open("/tmp/devfd", O_CREAT | O_RDWR | O_TRUNC, 0644);
	if (fd != 3) dup2(fd, 3), close(fd);
	write(3, "hello\n", 6);
	look("/dev/fd");
	look("/dev/fd/");
	look("/dev/stdin");
	look("/dev/stdout");
	look("/dev/stderr");
	look("/dev/fd/3");
	look("/proc/self/fd/3");
	look("/dev/fd/99");

	DIR *d = opendir("/dev");
	for (struct dirent *e; d && (e = readdir(d));)
		if (!strcmp(e->d_name, "fd") || !strcmp(e->d_name, "stdin")) printf("entry %s link %d\n", e->d_name, e->d_type == DT_LNK);
	if (d) closedir(d);
	d = opendir("/dev/fd");
	int seen = 0;
	for (struct dirent *e; d && (e = readdir(d));) if (!strcmp(e->d_name, "3")) seen = e->d_type == DT_LNK;
	printf("3 listed as a link %d\n", seen);
	if (d) closedir(d);

	char got[16] = "";
	int again = open("/dev/fd/3", O_RDONLY);
	lseek(again, 0, SEEK_SET);
	read(again, got, 6);
	printf("through /dev/fd/3: %s", got);
	printf("nofollow /dev/fd: %s\n", open("/dev/fd", O_RDONLY | O_NOFOLLOW) < 0 ? why(errno) : "0");
	printf("nofollow /dev/stdin: %s\n", open("/dev/stdin", O_RDONLY | O_NOFOLLOW) < 0 ? why(errno) : "0");
	printf("create /dev/stdout exclusive: %s\n", open("/dev/stdout", O_CREAT | O_EXCL | O_WRONLY, 0600) < 0 ? why(errno) : "0");
	int ends[2];
	pipe(ends);
	char path[32], back[8] = "";
	snprintf(path, sizeof path, "/dev/fd/%d", ends[1]);
	int out = open(path, O_WRONLY);
	write(out, "pipe\n", 5);
	read(ends[0], back, 5);
	printf("a pipe through /dev/fd: %s", back);

	int walked = nftw("/dev", visit, 16, FTW_PHYS);
	printf("walk %d inside %d links %d\n", walked, inside, links);
	unlink("/tmp/devfd");
	return 0;
}
