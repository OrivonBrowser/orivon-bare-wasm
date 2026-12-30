// args: one two
// env: GIVEN=yes
// build: fork
// covers: f:atol f:getpgrp f:getppid f:getsid f:lstat f:open f:read f:readdir f:sscanf f:stat f:statfs f:write
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/vfs.h>
#include <sys/wait.h>
#include <unistd.h>

#define SAY(x) printf("%s: %s\n", #x, (x) ? "yes" : "no")

static char buf[1 << 16];

static int slurp(const char *path)
{
	int fd = open(path, O_RDONLY);
	if (fd < 0) return -1;
	int n = 0, got;
	while (n < sizeof buf - 1 && (got = read(fd, buf + n, sizeof buf - 1 - n)) > 0) n += got;
	close(fd);
	buf[n] = 0;
	return n;
}

static int has(const char *path, const char *text)
{
	return slurp(path) >= 0 && strstr(buf, text) != 0;
}

static int link_is(const char *path, const char *want)
{
	char out[PATH_MAX];
	ssize_t n = readlink(path, out, sizeof out - 1);
	if (n < 0) return 0;
	out[n] = 0;
	return want ? !strcmp(out, want) : 1;
}

static int prefix_link(const char *path, const char *start)
{
	char out[PATH_MAX];
	ssize_t n = readlink(path, out, sizeof out - 1);
	if (n < 0) return 0;
	out[n] = 0;
	return !strncmp(out, start, strlen(start));
}

static int listed(const char *dir, const char *name)
{
	DIR *d = opendir(dir);
	if (!d) return 0;
	struct dirent *e;
	int found = 0;
	while ((e = readdir(d))) if (!strcmp(e->d_name, name)) found = 1;
	closedir(d);
	return found;
}

static void *thread(void *arg)
{
	char path[64];
	snprintf(path, sizeof path, "/proc/self/task/%d/stat", gettid());
	*(int *)arg = slurp(path) > 0 && atoi(buf) == gettid();
	*(int *)arg += has("/proc/thread-self/status", "\nPid:\t") ? 2 : 0;
	return 0;
}

int main(int argc, char **argv)
{
	char path[128], want[PATH_MAX], cwd[PATH_MAX];
	setenv("ADDED", "later", 1);
	int pid = getpid();
	snprintf(want, sizeof want, "%d", pid);
	SAY(link_is("/proc/self", want));
	struct stat st;
	SAY(lstat("/proc/self", &st) == 0 && S_ISLNK(st.st_mode));
	SAY(stat("/proc/self", &st) == 0 && S_ISDIR(st.st_mode));
	snprintf(path, sizeof path, "/proc/%d/stat", pid);
	SAY(slurp(path) > 0 && atoi(buf) == pid);

	/* stat: pid (comm) state ppid pgrp session tty ... */
	char comm[64], state;
	int p, ppid, pgrp, sid;
	slurp("/proc/self/stat");
	SAY(sscanf(buf, "%d (%63[^)]) %c %d %d %d", &p, comm, &state, &ppid, &pgrp, &sid) == 6);
	const char *me = strrchr(argv[0], '/');
	me = me ? me + 1 : argv[0];
	SAY(p == pid && ppid == getppid() && pgrp == getpgrp() && sid == getsid(0));
	SAY(state == 'R' && !strncmp(comm, me, 15));
	int fields = 1;
	for (char *c = strrchr(buf, ')') + 1; *c; c++) if (*c == ' ') fields++;
	printf("stat fields %d\n", fields + 1);

	snprintf(want, sizeof want, "%.15s\n", me);
	SAY(has("/proc/self/comm", want));
	int fd = open("/proc/self/comm", O_WRONLY);
	SAY(fd >= 0 && write(fd, "renamed", 7) == 7);
	close(fd);
	SAY(has("/proc/self/comm", "renamed\n") && has("/proc/self/status", "Name:\trenamed\n"));

	snprintf(want, sizeof want, "Pid:\t%d\n", pid);
	SAY(has("/proc/self/status", want));
	snprintf(want, sizeof want, "Uid:\t%d\t%d\t%d\t%d\n", getuid(), geteuid(), geteuid(), geteuid());
	SAY(has("/proc/self/status", want));
	SAY(has("/proc/self/status", "Threads:\t1\n") && has("/proc/self/status", "VmRSS:") && has("/proc/self/status", "SigBlk:\t"));
	SAY(slurp("/proc/self/statm") > 0 && atol(buf) > 0);

	int n = slurp("/proc/self/cmdline");
	SAY(n > 0 && buf[n - 1] == 0 && strstr(buf, me) != 0 && !strcmp(buf + strlen(buf) + 1, "one") && argc == 3);
	n = slurp("/proc/self/environ");
	int found = 0;
	for (int i = 0; i < n; i += strlen(buf + i) + 1) if (!strcmp(buf + i, "GIVEN=yes")) found = 1;
	SAY(found);

	getcwd(cwd, sizeof cwd);
	SAY(link_is("/proc/self/cwd", cwd) && link_is("/proc/self/root", "/"));
	SAY(link_is("/proc/self/exe", 0));
	SAY(stat("/proc/self/exe", &st) == 0 && S_ISREG(st.st_mode) && st.st_size > 0);
	int exe = open("/proc/self/exe", O_RDONLY);
	SAY(exe >= 0 && read(exe, buf, 4) == 4);
	close(exe);

	mkdir("/tmp/proc-test", 0700);
	chdir("/tmp/proc-test");
	SAY(link_is("/proc/self/cwd", "/tmp/proc-test"));
	int made = open("/proc/self/cwd/file", O_CREAT | O_WRONLY, 0600);
	SAY(made >= 0 && write(made, "text", 4) == 4);
	close(made);
	SAY(has("/proc/self/cwd/file", "text"));

	int kept = open("file", O_RDONLY);
	snprintf(path, sizeof path, "/proc/self/fd/%d", kept);
	SAY(link_is(path, "/tmp/proc-test/file"));
	SAY(lstat(path, &st) == 0 && S_ISLNK(st.st_mode));
	SAY(has(path, "text"));
	snprintf(want, sizeof want, "%d", kept);
	SAY(listed("/proc/self/fd", want) && listed("/proc/self/fd", "0"));
	snprintf(path, sizeof path, "/proc/self/fdinfo/%d", kept);
	lseek(kept, 2, SEEK_SET);
	SAY(has(path, "pos:\t2\n") && has(path, "flags:\t0"));
	unlink("file");
	snprintf(path, sizeof path, "/proc/self/fd/%d", kept);
	SAY(link_is(path, "/tmp/proc-test/file (deleted)"));
	close(kept);

	int ends[2];
	pipe(ends);
	snprintf(path, sizeof path, "/proc/self/fd/%d", ends[0]);
	SAY(prefix_link(path, "pipe:["));
	close(ends[0]);
	close(ends[1]);

	SAY(listed("/proc", "self") && listed("/proc", "cpuinfo") && listed("/proc", "meminfo"));
	snprintf(want, sizeof want, "%d", pid);
	SAY(listed("/proc", want) && listed("/proc/self", "status") && listed("/proc/self/task", want));

	SAY(has("/proc/self/maps", "[stack]") && has("/proc/self/maps", "r-xp") && has("/proc/self/maps", "rw-p"));
	SAY(has("/proc/self/limits", "Max open files") && has("/proc/self/limits", "Soft Limit"));
	SAY(has("/proc/self/mounts", " /proc proc ") && has("/proc/mounts", " / ") && has("/proc/self/mountinfo", " - proc "));
	SAY(slurp("/proc/self/cgroup") > 0 && slurp("/proc/self/oom_score_adj") > 0 && slurp("/proc/self/io") >= 0);
	SAY(slurp("/proc/self/auxv") > 0);
	SAY(link_is("/proc/self/ns/pid", 0) && prefix_link("/proc/self/ns/net", "net:["));

	pthread_t t;
	int ok = 0;
	pthread_create(&t, 0, thread, &ok);
	pthread_join(t, 0);
	printf("thread %d\n", ok);

	/* a child sees its parent, and the parent sees the child */
	int gate[2];
	pipe(gate);
	int child = fork();
	if (child == 0) {
		char c;
		snprintf(want, sizeof want, "PPid:\t%d\n", pid);
		int good = has("/proc/self/status", want);
		snprintf(path, sizeof path, "/proc/%d/cmdline", pid);
		good = good && has(path, me);
		read(gate[0], &c, 1);
		_exit(good ? 0 : 1);
	}
	snprintf(path, sizeof path, "/proc/%d/stat", child);
	SAY(slurp(path) > 0 && atoi(buf) == child);
	snprintf(want, sizeof want, "%d", child);
	SAY(listed("/proc", want));
	write(gate[1], "x", 1);
	int status;
	waitpid(child, &status, 0);
	SAY(WIFEXITED(status) && WEXITSTATUS(status) == 0);
	SAY(stat(path, &st) == -1 && errno == ENOENT);

	struct statfs fs;
	SAY(statfs("/proc", &fs) == 0 && fs.f_type == 0x9fa0);
	SAY(stat("/proc/cpuinfo", &st) == 0 && S_ISREG(st.st_mode) && st.st_size == 0);
	errno = 0;
	SAY(open("/proc/cpuinfo", O_WRONLY) == -1 && errno == EACCES);
	errno = 0;
	SAY(open("/proc/no-such", O_RDONLY) == -1 && errno == ENOENT);
	rmdir("/tmp/proc-test");
	return 0;
}
