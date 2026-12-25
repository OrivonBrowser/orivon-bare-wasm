// drive <script> <program> [args]: runs the program on a pseudo terminal and types what the script says, printing every
// byte the screen got, escaped, so two systems can be compared. Script lines: "< text" waits until the screen shows it,
// "> keys" types (\r \n \t \e \xHH), "~ cols rows" resizes, "$" waits for the program to end.
#include <poll.h>
#include <pty.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <unistd.h>

static char screen[1 << 20];
static size_t len, mark;
static int m;

static int more(int ms)
{
	struct pollfd p = { m, POLLIN, 0 };
	if (poll(&p, 1, ms) <= 0) return 0;
	int n = read(m, screen + len, sizeof screen - 1 - len);
	if (n <= 0) return 0;
	len += n;
	return 1;
}

static int until(const char *want)
{
	size_t n = strlen(want);
	for (;;) {
		for (size_t i = mark; i + n <= len; i++)
			if (!memcmp(screen + i, want, n)) { mark = i + n; return 1; }
		if (!more(8000)) return 0;
	}
}

static void settle(void) { while (more(150)) {} }

static void show(void)
{
	static size_t shown;
	for (; shown < len; shown++) {
		unsigned char c = screen[shown];
		if (c == '\n') printf("\\n\n");
		else if (c >= 32 && c < 127) putchar(c);
		else printf("\\x%02x", c);
	}
	printf("\n");
}

static int decode(const char *in, char *out)
{
	int n = 0;
	for (; *in && *in != '\n'; in++) {
		if (*in != '\\') { out[n++] = *in; continue; }
		switch (*++in) {
		case 'r': out[n++] = '\r'; break;
		case 'n': out[n++] = '\n'; break;
		case 't': out[n++] = '\t'; break;
		case 'e': out[n++] = 27; break;
		case 'x': { unsigned v; sscanf(in + 1, "%2x", &v); out[n++] = v; in += 2; break; }
		default: out[n++] = *in;
		}
	}
	out[n] = 0;
	return n;
}

int main(int argc, char **argv)
{
	FILE *script = fopen(argv[1], "r");
	if (!script) { perror(argv[1]); return 2; }
	setenv("TERM", "xterm", 1);
	setenv("LANG", "C", 1);
	struct winsize w = { 24, 80, 0, 0 };
	fflush(stdout);
	pid_t pid = forkpty(&m, 0, 0, &w);
	if (pid == 0) {
		extern char **environ;
		// Not execv: the environment changed here must reach the program.
		execve(argv[2], argv + 2, environ);
		perror("execv");
		_exit(127);
	}
	char line[1024], text[1024];
	int status = 0, ended = 0;
	while (fgets(line, sizeof line, script)) {
		if (line[0] == '<') {
			decode(line + 2, text);
			if (!until(text)) { printf("MISSING %s", line + 2); break; }
		} else if (line[0] == '>') {
			settle();
			int n = decode(line + 2, text);
			write(m, text, n);
		} else if (line[0] == '~') {
			settle();
			int c, r;
			sscanf(line + 1, "%d %d", &c, &r);
			struct winsize s = { r, c, 0, 0 };
			ioctl(m, TIOCSWINSZ, &s);
		} else if (line[0] == '$') {
			while (more(8000)) {}
			// Not a wait without end for a program that stays.
			for (int i = 0; i < 50 && !(ended = waitpid(pid, &status, WNOHANG) == pid); i++) usleep(100000);
		}
	}
	settle();
	show();
	if (ended) printf("status %d %d\n", WIFEXITED(status) ? WEXITSTATUS(status) : -1, WIFSIGNALED(status) ? WTERMSIG(status) : 0);
	else { kill(pid, SIGKILL); printf("still running\n"); }
	return 0;
}
