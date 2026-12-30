// What a folder's size and blocks are, and what du and ls -l add up over a small tree.
// covers: f:lstat
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static long total;
static void show (const char *path)
{
	struct stat st;
	if (lstat(path, &st)) { printf("%s: no stat\n", path); return; }
	total += st.st_blocks;
	printf("%s: size %lld blocks %lld\n", path, (long long)st.st_size, (long long)st.st_blocks);
}
static void file (const char *path, int bytes)
{
	static char zeros[10000];
	memset(zeros, 'x', sizeof zeros);
	int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	write(fd, zeros, bytes);
	close(fd);
}
int main (void)
{
	mkdir("tree", 0755);
	mkdir("tree/sub", 0755);
	file("tree/empty", 0);
	file("tree/one", 1);
	file("tree/sub/page", 4096);
	file("tree/sub/more", 10000);
	symlink("one", "tree/link");
	const char *all[] = { "tree", "tree/sub", "tree/empty", "tree/one", "tree/sub/page", "tree/sub/more", "tree/link" };
	for (int i = 0; i < 7; i++) show(all[i]);
	printf("du -s: %ld KiB\n", total / 2);
	struct stat st;
	int fd = open("tree/sub", O_RDONLY);
	fstat(fd, &st);
	printf("fstat of a folder: %lld\n", (long long)st.st_size);
	struct statx sx;
	statx(AT_FDCWD, "tree", 0, STATX_BASIC_STATS, &sx);
	printf("statx: size %llu blocks %llu\n", (unsigned long long)sx.stx_size, (unsigned long long)sx.stx_blocks);
	stat(".", &st);
	printf(". : %lld\n", (long long)st.st_size);
	unlink("tree/sub/page"); unlink("tree/sub/more"); rmdir("tree/sub");
	unlink("tree/empty"); unlink("tree/one"); unlink("tree/link"); rmdir("tree");
	return 0;
}
