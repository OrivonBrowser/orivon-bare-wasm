// build: fork
// A vfork child borrows the parent's memory, where the library keeps the working folder. Whatever the child does, the
// parent goes on resolving names from its own, also one that had not asked for a name yet.
// covers: f:chdir f:stat
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static void parent_finds(const char *after) {
	struct stat s;
	printf("after a child that %s: file %s, file below %s\n", after, stat("marker", &s) == 0 ? "found" : "lost",
		stat("inner/marker", &s) == 0 ? "found" : "lost");
	fflush(stdout);
}

/* Each case starts the program again, so that nothing has been resolved by name before the vfork. */
static void again(const char *what) {
	pid_t child = fork();
	if (child == 0) {
		execl("/proc/self/exe", "vfork-folder", what, (char *)0);
		_exit(1);
	}
	waitpid(child, 0, 0);
}

int main(int argc, char **argv) {
	if (argc > 1 && !strcmp(argv[1], "nothing")) return 0;
	if (argc > 1) {
		struct stat s;
		pid_t child = vfork();
		if (child == 0) {
			if (!strcmp(argv[1], "looks")) stat("marker", &s);
			else if (!strcmp(argv[1], "moves")) chdir("inner");
			else execl("/proc/self/exe", "vfork-folder", "nothing", (char *)0);
			_exit(0);
		}
		waitpid(child, 0, 0);
		parent_finds(argv[1]);
		return 0;
	}
	mkdir("folder", 0755);
	mkdir("folder/inner", 0755);
	fclose(fopen("folder/marker", "w"));
	fclose(fopen("folder/inner/marker", "w"));
	chdir("folder");
	again("looks");
	again("moves");
	again("execs");
	return 0;
}
