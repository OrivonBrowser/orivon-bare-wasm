// nftw told how to go on by its function's answer, on trees of every shape, and posix_spawn's close of every descriptor from a number on.
// build: fork
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <ftw.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;
static char *seen[200];
static int count, answer;
static const char *at;

static int visit(const char *path, const struct stat *st, int type, struct FTW *f)
{
	char line[200];
	snprintf(line, sizeof line, "%s:%s:%d", path, type == FTW_F ? "file" : type == FTW_D ? "folder" : type == FTW_DP ? "after" : "other", f->level);
	seen[count++] = strdup(line);
	return !strcmp(path, at) ? answer : FTW_CONTINUE;
}

static int order(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

static void walk(const char *place, int what, int flags)
{
	at = place, answer = what, count = 0;
	int r = nftw("top", visit, 10, FTW_PHYS | FTW_ACTIONRETVAL | flags);
	qsort(seen, count, sizeof *seen, order);
	printf("%s %d %x: %d", place, what, flags, r);
	for (int i = 0; i < count; i++) printf(" %s", seen[i]), free(seen[i]);
	printf("\n");
}

static int listing(void)
{
	for (int fd = 0; fd < 64; fd++) if (fcntl(fd, F_GETFD) >= 0) printf(" %d", fd);
	printf("\n");
	return 0;
}

static void child(char *self, posix_spawn_file_actions_t *a, const char *what)
{
	char *argv[] = { self, "list", 0 };
	pid_t pid;
	int status = -1;
	printf("%s:", what);
	fflush(stdout);
	int r = posix_spawn(&pid, self, a, 0, argv, environ);
	if (r) printf(" %s\n", strerrorname_np(r));
	else waitpid(pid, &status, 0);
	if (status) printf("status %d\n", status);
}

int main(int argc, char **argv)
{
	if (argc > 1) return listing();
	// One file or folder at each level, so that the order of a folder's names does not matter.
	mkdir("top", 0755), mkdir("top/a", 0755), mkdir("top/a/b", 0755), mkdir("top/a/b/c", 0755);
	close(open("top/a/b/c/file", O_CREAT | O_WRONLY, 0644));
	static const char *places[] = { "top", "top/a", "top/a/b", "top/a/b/c/file", "none" };
	static const int answers[] = { FTW_CONTINUE, FTW_STOP, FTW_SKIP_SUBTREE, FTW_SKIP_SIBLINGS };
	for (int f = 0; f < 2; f++) for (int p = 0; p < 5; p++) for (int a = 0; a < 4; a++) walk(places[p], answers[a], f ? FTW_DEPTH : 0);
	// Beside others: a folder left out does not end the walk, and the files after it are told.
	mkdir("top/a/d", 0755), mkdir("top/a/e", 0755);
	close(open("top/a/d/in", O_CREAT | O_WRONLY, 0644)), close(open("top/a/e/in", O_CREAT | O_WRONLY, 0644));
	walk("top/a/d", FTW_SKIP_SUBTREE, 0);
	walk("top/a/b", FTW_SKIP_SUBTREE, 0);
	walk("top/a/d/in", FTW_SKIP_SIBLINGS, 0);
	walk("top/a/b", FTW_SKIP_SUBTREE, FTW_CHDIR);
	unlink("top/a/b/c/file"), unlink("top/a/d/in"), unlink("top/a/e/in");
	rmdir("top/a/b/c"), rmdir("top/a/b"), rmdir("top/a/d"), rmdir("top/a/e"), rmdir("top/a"), rmdir("top");

	for (int fd = 3; fd < 64; fd++) close(fd);
	int null = open("/dev/null", O_RDWR);
	dup2(null, 9), dup2(null, 10), dup2(null, 40);
	posix_spawn_file_actions_t a;
	child(argv[0], 0, "all");
	posix_spawn_file_actions_init(&a);
	printf("add %d", posix_spawn_file_actions_addclosefrom_np(&a, 10));
	printf(" %s\n", strerrorname_np(posix_spawn_file_actions_addclosefrom_np(&a, -1)));
	child(argv[0], &a, "from 10");
	posix_spawn_file_actions_adddup2(&a, 1, 20);
	child(argv[0], &a, "then 20 made");
	posix_spawn_file_actions_addclosefrom_np(&a, 9);
	child(argv[0], &a, "and closed from 9");
	posix_spawn_file_actions_destroy(&a);
	posix_spawn_file_actions_init(&a);
	posix_spawn_file_actions_adddup2(&a, 1, 3);
	posix_spawn_file_actions_addopen(&a, 7, "/dev/null", O_RDONLY, 0);
	posix_spawn_file_actions_addclosefrom_np(&a, 4);
	child(argv[0], &a, "3 kept");
	posix_spawn_file_actions_destroy(&a);
	posix_spawn_file_actions_init(&a);
	posix_spawn_file_actions_addclosefrom_np(&a, 60);
	child(argv[0], &a, "nothing there");
	posix_spawn_file_actions_destroy(&a);
	return 0;
}
