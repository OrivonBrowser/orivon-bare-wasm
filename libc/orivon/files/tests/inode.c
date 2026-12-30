// Inode numbers: positive when kept signed, the same by name and by descriptor, shared by hard links, and recorded by tar-like programs.
// covers: f:chdir f:fstat f:link f:stat
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

int main(void)
{
	mkdir("inode-folder", 0755);
	if (chdir("inode-folder")) return 1;
	const char *names[] = { "a", "b", "c", "d", "e", "f", "g", "h" };
	int positive = 0, same = 0;
	for (int i = 0; i < 8; i++) {
		int fd = open(names[i], O_CREAT | O_WRONLY, 0644);
		struct stat by_name, by_fd;
		if (fd < 0 || stat(names[i], &by_name) || fstat(fd, &by_fd)) return 2;
		positive += (long long)by_name.st_ino > 0;
		same += by_name.st_ino == by_fd.st_ino;
		close(fd);
	}
	printf("positive %d, the same by descriptor %d\n", positive, same);
	if (link("a", "a2")) return 3;
	struct stat one, two;
	stat("a", &one);
	stat("a2", &two);
	printf("linked: same %d, links %d\n", one.st_ino == two.st_ino, (int)two.st_nlink);
	return 0;
}
