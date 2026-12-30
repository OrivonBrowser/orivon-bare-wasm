// The line discipline: what keys typed at the master become for a reader of the other end, and what is echoed.
// covers: f:poll f:read
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pty.h>
#include <stdio.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

static int m, s;

static void show(const char *what, const char *b, int n)
{
	printf("%s %d:", what, n);
	for (int i = 0; i < n; i++) {
		unsigned char c = b[i];
		if (c >= 32 && c < 127) printf("%c", c); else printf("\\x%02x", c);
	}
	printf("\n");
}

static void drain(int fd, const char *what)
{
	char b[4096]; int n = 0;
	struct pollfd p = { fd, POLLIN, 0 };
	while (n < (int)sizeof b && poll(&p, 1, 100) > 0 && (p.revents & POLLIN)) {
		int got = read(fd, b + n, sizeof b - n);
		if (got <= 0) break;
		n += got;
	}
	if (n) show(what, b, n);
}

static void readlines(void)
{
	char b[256];
	struct pollfd p = { s, POLLIN, 0 };
	for (int i = 0; i < 5 && poll(&p, 1, 100) > 0; i++) show("read", b, read(s, b, sizeof b));
}

static void type(const char *label, const char *keys)
{
	printf("-- %s\n", label);
	write(m, keys, strlen(keys));
	drain(m, "echo");
	readlines();
}

static struct termios base;
static void set(unsigned iflag_on, unsigned iflag_off, unsigned lflag_on, unsigned lflag_off, unsigned oflag_on, unsigned oflag_off)
{
	struct termios t = base;
	t.c_iflag = (t.c_iflag | iflag_on) & ~iflag_off;
	t.c_lflag = (t.c_lflag | lflag_on) & ~lflag_off;
	t.c_oflag = (t.c_oflag | oflag_on) & ~oflag_off;
	tcsetattr(s, TCSANOW, &t);
}

int main(void)
{
	openpty(&m, &s, 0, 0, 0);
	tcgetattr(s, &base);
	type("plain", "hello\r");
	type("erase", "ab\x7f""c\n");
	type("erase control", "a\x01\x7f\n");
	type("erase empty", "\x7f\x7fz\n");
	type("kill", "abc\x15xy\n");
	type("werase", "one two-three\x17""x\n");
	type("werase spaces", "ab cd  \x17\n");
	type("tab erase", "a\tb\x7f\x7f\x7f!\n");
	type("control echo", "a\x02\tb\n");
	type("eof with text", "abc\x04");
	type("eof empty", "\x04");
	type("lnext", "a\x16\x03""b\n");
	type("lnext eof", "\x16\x04\n");
	type("reprint", "abc\x12\n");
	type("crlf", "a\r\nb\n");
	set(0, ICRNL, 0, 0, 0, 0); type("no icrnl", "a\r\n");
	set(IGNCR, 0, 0, 0, 0, 0); type("igncr", "a\rb\n");
	set(INLCR, 0, 0, 0, 0, 0); type("inlcr", "a\n\x04");
	set(ISTRIP, 0, 0, 0, 0, 0); type("istrip", "\xc1\n");
	set(IUTF8, 0, 0, 0, 0, 0); type("iutf8 erase", "a\xc3\xa9\x7f\n");
	set(0, IUTF8, 0, 0, 0, 0); type("bytes erase", "a\xc3\xa9\x7f\n");
	set(0, 0, 0, ECHO, 0, 0); type("no echo", "secret\x7f\n");
	set(0, 0, ECHONL, ECHO, 0, 0); type("echonl", "quiet\n");
	set(0, 0, 0, ECHOE, 0, 0); type("no echoe", "ab\x7f\n");
	set(0, 0, 0, ECHOKE, 0, 0); type("no echoke", "ab\x15\n");
	set(0, 0, 0, ECHOK | ECHOKE, 0, 0); type("no echok", "ab\x15\n");
	set(0, 0, 0, ECHOCTL, 0, 0); type("no echoctl", "a\x02\x7f\n");
	set(0, 0, 0, IEXTEN, 0, 0); type("no iexten", "ab \x17\x16\n");
	{
		struct termios t = base; t.c_cc[VERASE] = '#'; t.c_cc[VKILL] = '@'; t.c_cc[VEOL] = ';'; t.c_cc[VEOL2] = '|'; t.c_cc[VEOF] = 0;
		tcsetattr(s, TCSANOW, &t);
		type("own chars", "ab#c@de;fg|h\x04\n");
	}
	printf("-- output\n");
	set(0, 0, 0, 0, 0, 0);
	write(s, "a\nb\r\tc\n", 7); drain(m, "out");
	set(0, 0, 0, 0, 0, OPOST); write(s, "a\nb", 3); drain(m, "raw out");
	set(0, 0, 0, 0, OCRNL, ONLCR); write(s, "a\rb\n", 4); drain(m, "ocrnl");
	set(0, 0, 0, 0, XTABS, 0); write(s, "ab\tc\n", 5); drain(m, "xtabs");
	set(0, 0, 0, 0, ONOCR, 0); write(s, "\rab\r", 4); drain(m, "onocr");
	set(0, 0, 0, 0, 0, 0);

	printf("-- stop and start\n");
	write(m, "\x13", 1);
	// Linux acts on what the master wrote a moment later.
	usleep(20000);
	fcntl(s, F_SETFL, O_NONBLOCK);
	int r = write(s, "held\n", 5);
	printf("write while stopped: %s\n", r < 0 && errno == EAGAIN ? "EAGAIN" : "taken");
	write(m, "\x11", 1);
	usleep(20000);
	r = write(s, "gone\n", 5);
	printf("write after start: %d\n", r);
	drain(m, "out");
	char b[8];
	r = read(s, b, sizeof b);
	printf("nothing typed: %s\n", r < 0 && errno == EAGAIN ? "EAGAIN" : "other");
	fcntl(s, F_SETFL, 0);

	printf("-- flush\n");
	write(m, "typed\nmore\n", 11);
	drain(m, "echo");
	tcflush(s, TCIFLUSH);
	struct pollfd p = { s, POLLIN, 0 };
	printf("readable after flush %d\n", poll(&p, 1, 50));
	write(m, "half", 4);
	drain(m, "echo");
	printf("half a line readable %d\n", poll(&p, 1, 50));
	struct termios t = base; t.c_lflag &= ~ICANON; tcsetattr(s, TCSANOW, &t);
	readlines();
	tcsetattr(s, TCSANOW, &base);
	printf("-- long line\n");
	for (int i = 0; i < 500; i++) write(m, "0123456789", 10);
	write(m, "\n", 1);
	static char big[8192];
	int total = 0;
	while (poll(&p, 1, 100) > 0) { total = read(s, big, sizeof big); break; }
	printf("read %d ends newline %d\n", total, total > 0 && big[total - 1] == '\n');
	return 0;
}
