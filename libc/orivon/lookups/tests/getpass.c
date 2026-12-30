// build: fork
// limit: 120
// covers: f:getpass
// A password asked for on a terminal: the prompt is written, what is typed comes back without its newline and is not echoed, and
// the terminal echoes again afterwards. Without a controlling terminal it reads standard input.
#include <pty.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

static char seen[4096];
static int got;
static void until(int fd, const char *what) {
	while (!strstr(seen, what) && got < (int)sizeof seen - 1) {
		int n = read(fd, seen + got, sizeof seen - 1 - got);
		if (n <= 0) break;
		got += n;
		seen[got] = 0;
	}
}
static void run(const char *name, const char *typed) {
	int fd;
	got = 0;
	seen[0] = 0;
	fflush(stdout);
	pid_t pid = forkpty(&fd, 0, 0, 0);
	if (!pid) {
		char *p = getpass("Secret: ");
		struct termios t;
		tcgetattr(0, &t);
		printf("got %zu [%.12s] echo %d\n", p ? strlen(p) : 0, p ? p : "NULL", (t.c_lflag & ECHO) != 0);
		fflush(stdout);
		_exit(0);
	}
	until(fd, "Secret: ");
	write(fd, typed, strlen(typed));
	until(fd, " echo 1");
	int status;
	waitpid(pid, &status, 0);
	close(fd);
	char *g = strstr(seen, "got ");
	printf("%s: prompt %d echoed %d %.*s\n", name, strstr(seen, "Secret: ") != 0, strstr(seen, "hunter2") && strstr(seen, "hunter2") < g, g ? (int)strcspn(g, "\r\n") : 0, g ? g : "");
}
int main(void) {
	run("plain", "hunter2\n");
	run("empty", "\n");
	run("erase", "huntx\177er2\n");
	run("end of file", "\004");
	return 0;
}
