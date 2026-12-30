// build: fork
// What lscpu, lsmem, lsblk, lslocks, vmstat and pmap read: facts about the form of each file, never its numbers.
// covers: f:fcntl f:getpid f:sscanf
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static char text[65536];

static const char *slurp(const char *path)
{
	int fd = open(path, O_RDONLY);
	if (fd < 0) return NULL;
	ssize_t n = 0, more;
	while ((more = read(fd, text + n, sizeof text - 1 - n)) > 0) n += more;
	close(fd);
	text[n] = 0;
	return text;
}

static int folder(const char *path)
{
	struct stat st;
	return !stat(path, &st) && S_ISDIR(st.st_mode);
}

static void has(const char *path, const char *word)
{
	const char *got = slurp(path);
	printf("%s: %s %d\n", path, word, got && strstr(got, word) != NULL);
}

// The line of /proc/locks that this process's lock of that kind makes, on the file of that inode.
static int listed(const char *kind, const char *mode, int pid, unsigned long inode)
{
	const char *got = slurp("/proc/locks");
	while (got && *got) {
		char family[16], advisory[16], how[16];
		unsigned major, minor;
		long who, node;
		char from[24], to[24];
		if (sscanf(got, "%*d: %15s %15s %15s %ld %x:%x:%ld %23s %23s", family, advisory, how, &who, &major, &minor, &node, from, to) == 9 &&
		    !strcmp(family, kind) && !strcmp(how, mode) && who == pid && (unsigned long)node == inode) return 1;
		got = strchr(got, '\n');
		if (got) got++;
	}
	return 0;
}

int main(void)
{
	setvbuf(stdout, 0, _IONBF, 0);
	printf("cpumap %d\n", slurp("/sys/devices/system/node/node0/cpumap") != NULL);
	printf("cpu lists %d %d %d\n", slurp("/sys/devices/system/cpu/online") != NULL, slurp("/sys/devices/system/cpu/possible") != NULL, slurp("/sys/devices/system/cpu/kernel_max") != NULL);
	printf("block size %d\n", slurp("/sys/devices/system/memory/block_size_bytes") != NULL && strtoul(text, 0, 16) > 0);
	has("/sys/devices/system/memory/memory0/state", "online");
	printf("sys dev block %d %d\n", folder("/sys/dev/block"), folder("/sys/block"));
	has("/proc/vmstat", "nr_free_pages");
	has("/proc/diskstats", "");
	printf("slabinfo %d\n", slurp("/proc/slabinfo") == NULL && errno == EACCES);
	has("/proc/self/smaps", "Private_Dirty:");

	int fd = open("/tmp/hardware.lock", O_CREAT | O_RDWR, 0600);
	struct stat st;
	fstat(fd, &st);
	struct flock range = { .l_type = F_WRLCK, .l_whence = SEEK_SET, .l_start = 0, .l_len = 10 };
	printf("lock %d\n", fcntl(fd, F_SETLK, &range));
	printf("posix listed %d\n", listed("POSIX", "WRITE", getpid(), st.st_ino));
	range.l_type = F_UNLCK;
	fcntl(fd, F_SETLK, &range);
	printf("after unlock %d\n", listed("POSIX", "WRITE", getpid(), st.st_ino));
	flock(fd, LOCK_SH);
	printf("flock listed %d\n", listed("FLOCK", "READ", getpid(), st.st_ino));
	close(fd);
	unlink("/tmp/hardware.lock");
	return 0;
}
