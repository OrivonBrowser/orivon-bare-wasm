// build: fork
// limit: 60
// A program on the other end of forkpty: what a shell or a test driver does with it.
// covers: f:ioctl f:isatty f:poll f:signal f:ttyname f:write
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pty.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>
#include <utmp.h>

static char seen[8192]; static int len;

static int until(int m, const char *want)
{
	struct pollfd p = { m, POLLIN, 0 };
	while (!strstr(seen, want)) {
		if (poll(&p, 1, 30000) <= 0) return 0;
		int n = read(m, seen + len, sizeof seen - 1 - len);
		if (n <= 0) return 0;
		len += n; seen[len] = 0;
	}
	return 1;
}

static void expect(int m, const char *send, const char *want)
{
	len = 0; seen[0] = 0;
	if (send) write(m, send, strlen(send));
	if (until(m, want)) printf("seen\n"); else printf("MISSING %s: [%s] %d\n", want, seen, errno);
}

static volatile sig_atomic_t interrupted, resized;
static void on_int(int s) { interrupted = 1; }
static void on_winch(int s) { resized = 1; }

static void child(void)
{
	struct sigaction a = { 0 };
	a.sa_handler = on_int; sigaction(SIGINT, &a, 0);
	a.sa_handler = on_winch; sigaction(SIGWINCH, &a, 0);
	struct winsize w;
	ioctl(0, TIOCGWINSZ, &w);
	printf("tty %d%d%d size %dx%d name %d\n", isatty(0), isatty(1), isatty(2), w.ws_col, w.ws_row, !strncmp(ttyname(0), "/dev/pts/", 9));
	int t = open("/dev/tty", O_RDWR);
	write(t, "via dev tty\n", 12);
	close(t);
	fflush(stdout);
	// Both are taken only inside the wait, so one that comes between two waits is not missed.
	sigset_t held, waiting;
	sigemptyset(&held);
	sigaddset(&held, SIGINT);
	sigaddset(&held, SIGWINCH);
	sigprocmask(SIG_BLOCK, &held, &waiting);
	char line[128];
	for (;;) {
		struct pollfd in = { 0, POLLIN, 0 };
		int n = ppoll(&in, 1, 0, &waiting) < 0 ? -1 : read(0, line, sizeof line - 1);
		if (n < 0 && errno == EINTR) {
			if (interrupted) { printf("got INT\n"); interrupted = 0; }
			if (resized) { ioctl(0, TIOCGWINSZ, &w); printf("got WINCH %dx%d\n", w.ws_col, w.ws_row); resized = 0; }
			fflush(stdout);
			continue;
		}
		if (n <= 0) break;
		line[n] = 0;
		if (!strcmp(line, "pass\n")) {
			char *p = getpass("password: ");
			printf("heard %s\n", p);
		} else if (!strcmp(line, "quit\n")) {
			exit(7);
		} else printf("line %d\n", n);
		fflush(stdout);
	}
	printf("end of input\n");
	exit(3);
}

static void onhup(int s) { _exit(9); }

int main(void)
{
	int m, status;
	char name[64] = "";
	struct winsize w = { 30, 90, 0, 0 };
	fflush(stdout);
	pid_t pid = forkpty(&m, name, 0, &w);
	if (pid == 0) child();
	printf("forkpty %d name %d\n", pid > 0, !strncmp(name, "/dev/pts/", 9));
	len = 0;
	printf("%s\n", until(m, "tty 111 size 90x30 name 1") ? "seen" : "MISSING");
	printf("%s\n", until(m, "via dev tty") ? "seen" : "MISSING");
	expect(m, "abc\r", "line 4");
	expect(m, "\x03", "got INT");
	w.ws_col = 120; w.ws_row = 40;
	len = 0; seen[0] = 0;
	ioctl(m, TIOCSWINSZ, &w);
	printf("%s\n", until(m, "got WINCH 120x40") ? "seen" : "MISSING");
	expect(m, "pass\r", "password: ");
	expect(m, "s3cret\r", "heard s3cret");
	printf("secret echoed %d\n", !!strstr(seen, "s3cret\r\nheard"));
	expect(m, "\x04", "end of input");
	waitpid(pid, &status, 0);
	printf("status %d %d\n", WIFEXITED(status), WEXITSTATUS(status));
	struct pollfd p = { m, POLLIN, 0 };
	poll(&p, 1, 1000);
	int n;
	while ((n = read(m, seen, sizeof seen)) > 0) ;
	printf("after exit %s\n", n < 0 && errno == EIO ? "EIO" : "other");
	close(m);

	printf("-- ctrl-c ends a child that does not catch it\n");
	fflush(stdout);
	pid = forkpty(&m, 0, 0, 0);
	if (pid == 0) { printf("ready\n"); fflush(stdout); for (;;) sleep(1); }
	len = 0; seen[0] = 0;
	until(m, "ready");
	write(m, "\x03", 1);
	waitpid(pid, &status, 0);
	printf("signalled %d %d\n", WIFSIGNALED(status), WTERMSIG(status) == SIGINT);
	close(m);

	printf("-- closing the master hangs up\n");
	fflush(stdout);
	pid = forkpty(&m, 0, 0, 0);
	if (pid == 0) { signal(SIGHUP, onhup); printf("ready\n"); fflush(stdout); for (;;) sleep(1); }
	len = 0; seen[0] = 0;
	until(m, "ready");
	close(m);
	waitpid(pid, &status, 0);
	printf("hung up %d %d\n", WIFEXITED(status), WEXITSTATUS(status));

	printf("-- login_tty and exec\n");
	fflush(stdout);
	int s;
	openpty(&m, &s, 0, 0, 0);
	pid = fork();
	if (pid == 0) {
		close(m);
		login_tty(s);
		printf("child tty %d\n", isatty(1));
		fflush(stdout);
		_exit(0);
	}
	close(s);
	len = 0; seen[0] = 0;
	printf("%s\n", until(m, "child tty 1") ? "seen" : "MISSING");
	waitpid(pid, &status, 0);
	close(m);
	return 0;
}
