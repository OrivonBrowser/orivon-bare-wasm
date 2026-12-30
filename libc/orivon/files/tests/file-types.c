// The type stat, fstat, statx and readdir answer for each kind of file, and for what mknod makes.
// covers: f:fstat f:lstat f:mkfifo f:mknod f:stat f:statx
#define _GNU_SOURCE
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <unistd.h>

static const char *kind(mode_t m) {
	return S_ISFIFO(m) ? "fifo" : S_ISSOCK(m) ? "socket" : S_ISREG(m) ? "file" : S_ISDIR(m) ? "folder" : S_ISCHR(m) ? "character" : S_ISLNK(m) ? "link" : S_ISBLK(m) ? "block" : "none";
}

int main(void) {
	struct stat s;
	struct statx x;
	int pipes[2], pair[2];
	printf("mkfifo %d\n", mkfifo("p", 0600));
	{ int r = stat("p", &s); printf("stat %d %s\n", r, kind(s.st_mode)); }
	{ int r = lstat("p", &s); printf("lstat %d %s\n", r, kind(s.st_mode)); }
	{ int r = statx(AT_FDCWD, "p", 0, STATX_BASIC_STATS, &x); printf("statx %d %s\n", r, kind(x.stx_mode)); }
	printf("mknod %d\n", mknod("q", S_IFIFO | 0600, 0));
	{ int r = stat("q", &s); printf("stat %d %s\n", r, kind(s.st_mode)); }
	printf("mknod device %d\n", mknod("d", S_IFCHR | 0600, makedev(1, 3)) < 0);
	pipe(pipes);
	{ int r = fstat(pipes[0], &s); printf("pipe %d %s\n", r, kind(s.st_mode)); }
	socketpair(AF_UNIX, SOCK_STREAM, 0, pair);
	{ int r = fstat(pair[0], &s); printf("socket %d %s\n", r, kind(s.st_mode)); }
	mkdir("f", 0700);
	{ int r = stat("f", &s); printf("folder %d %s\n", r, kind(s.st_mode)); }
	close(open("g", O_CREAT | O_WRONLY, 0600));
	{ int r = stat("g", &s); printf("file %d %s\n", r, kind(s.st_mode)); }
	symlink("g", "l");
	{ int r = lstat("l", &s); printf("link %d %s\n", r, kind(s.st_mode)); }
	DIR *here = opendir(".");
	struct dirent *e;
	const char *names[] = { "p", "f", "g", "l" };
	int types[4] = { 0 };
	while ((e = readdir(here)))
		for (int i = 0; i < 4; i++)
			if (!strcmp(e->d_name, names[i])) types[i] = e->d_type;
	printf("listed fifo %d folder %d file %d link %d\n", types[0] == DT_FIFO, types[1] == DT_DIR, types[2] == DT_REG, types[3] == DT_LNK);
	return 0;
}
