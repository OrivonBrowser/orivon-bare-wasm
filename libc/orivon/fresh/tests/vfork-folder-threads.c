// build: fork
// A vfork child changes its working folder and ends or starts a program, while other threads of the parent make files by a
// relative name and look for theirs: each file lands in the parent's folder, each time.
// covers: f:vfork f:chdir f:fchdir f:open
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

enum { THREADS = 3, MOST = 400, STARTS = 60 };
static atomic_int over, failed, made;

static void *writes(void *arg) {
	for (int i = 0; i < MOST && !(over && i > 20); i++) {
		char name[32];
		struct stat s;
		snprintf(name, sizeof name, "f-%d-%d", (int)(long)arg, i);
		int fd = open(name, O_CREAT | O_EXCL | O_WRONLY, 0644);
		if (fd < 0 || stat(name, &s) || stat("marker", &s)) failed++;
		if (fd >= 0) close(fd), made++;
	}
	return 0;
}

static int count(const char *folder) {
	DIR *d = opendir(folder);
	int n = 0;
	for (struct dirent *e; d && (e = readdir(d));) n += !strncmp(e->d_name, "f-", 2);
	if (d) closedir(d);
	return n;
}

int main(int argc, char **argv) {
	if (argc > 1) {
		struct stat s;
		return stat("inner-marker", &s) ? 9 : 5;
	}
	char where[4096], now[4096];
	struct stat s;
	mkdir("top", 0755);
	mkdir("top/inner", 0755);
	mkdir("top/inner/inner", 0755);
	close(open("top/marker", O_CREAT | O_WRONLY, 0644));
	close(open("top/inner/inner-marker", O_CREAT | O_WRONLY, 0644));
	chdir("top");
	getcwd(where, sizeof where);
	int inner = open("inner", O_RDONLY | O_DIRECTORY), wrong = 0;
	pthread_t threads[THREADS];
	for (long i = 0; i < THREADS; i++) pthread_create(&threads[i], 0, writes, (void *)i);
	for (int i = 0; i < STARTS; i++) {
		int status = 0;
		pid_t child = vfork();
		if (child == 0) {
			if (i % 2 ? chdir("inner") : fchdir(inner)) _exit(1);
			if (stat("inner-marker", &s)) _exit(2);
			if (i % 3 == 0) execl("/proc/self/exe", "again", "child", (char *)0);
			_exit(5);
		}
		waitpid(child, &status, 0);
		if (!WIFEXITED(status) || WEXITSTATUS(status) != 5) wrong++;
		if (stat("inner", &s) || stat("marker", &s)) wrong++;
		if (!getcwd(now, sizeof now) || strcmp(now, where)) wrong++;
	}
	over = 1;
	for (int i = 0; i < THREADS; i++) pthread_join(threads[i], 0);
	printf("children that saw another folder than theirs: %d\n", wrong);
	printf("names the threads did not find: %d\n", failed);
	printf("files in the parent's folder: %s, in the child's: %d\n", count(".") == made ? "all" : "not all", count("inner"));

	/* What the parent moves to later is its own, and the next child starts there. */
	chdir("inner");
	int status;
	pid_t child = vfork();
	if (child == 0) {
		int here = !stat("inner-marker", &s);
		chdir("inner");
		_exit(here * 2 + !!stat("inner-marker", &s));
	}
	waitpid(child, &status, 0);
	printf("a child of a parent that moved: %d, the parent after it: %s\n", WEXITSTATUS(status), stat("inner-marker", &s) ? "lost" : "found");

	/* A renamed folder keeps the parent and the child in it. */
	child = vfork();
	if (child == 0) {
		int bad = rename("../../top", "../../turned") != 0;
		_exit(bad * 2 + !!stat("inner-marker", &s));
	}
	waitpid(child, &status, 0);
	printf("a child that renamed the folder: %d, the parent after it: %s, by its name: %s\n", WEXITSTATUS(status),
		stat("inner-marker", &s) ? "lost" : "found", getcwd(now, sizeof now) && strstr(now, "/turned/inner") ? "the new one" : "another");
	return 0;
}
