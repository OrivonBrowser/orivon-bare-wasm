// Reading out of line mode: VMIN and VTIME, cfmakeraw, poll, and the master's side of each.
// covers: f:poll f:pthread_create f:read f:select
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <pty.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

static int m, s;

static long ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000 + t.tv_nsec / 1000000; }

static void mode(int min, int time)
{
	struct termios t;
	tcgetattr(s, &t);
	cfmakeraw(&t);
	t.c_cc[VMIN] = min; t.c_cc[VTIME] = time;
	tcsetattr(s, TCSAFLUSH, &t);
}

static void *later(void *keys)
{
	for (const char *k = keys; *k; k++) { usleep(40000); write(m, k, 1); }
	return 0;
}

// What a read waited for sets the least it may take. A loaded computer only makes it later, so nothing but a read that
// never ends on its own is held to a most.
static void readone(const char *label, int want, const char *typed, long least, const char *said)
{
	char b[64] = "";
	pthread_t th;
	if (typed) pthread_create(&th, 0, later, (void *)typed);
	long start = ms();
	int n = read(s, b, want);
	long took = ms() - start;
	if (typed) pthread_join(th, 0);
	printf("%s: %d [%.*s] %s\n", label, n, n > 0 ? n : 0, b, took < least ? "too soon" : took < 5000 ? said : "too late");
}

int main(void)
{
	openpty(&m, &s, 0, 0, 0);
	mode(0, 0);
	readone("min0 time0 empty", 8, 0, 0, "at once");
	write(m, "ab", 2); usleep(20000);
	readone("min0 time0 has", 8, 0, 0, "at once");
	mode(0, 2);
	readone("min0 time2 nothing", 8, 0, 180, "waited long");
	mode(0, 50);
	readone("min0 time2 one comes", 8, "x", 25, "waited");
	mode(3, 0);
	readone("min3 time0", 8, "abc", 100, "waited");
	write(m, "wxyz", 4); usleep(20000);
	readone("min3 asks 2", 2, 0, 0, "at once");
	readone("min3 rest short", 2, 0, 0, "at once");
	mode(5, 1);
	write(m, "q", 1); usleep(20000);
	readone("min5 time1 one byte", 8, 0, 75, "waited");
	mode(1, 0);
	write(m, "\x03\x04\r\x7f", 4); usleep(20000);
	char b[16];
	int n = read(s, b, sizeof b);
	printf("raw bytes %d: %d %d %d %d\n", n, b[0], b[1], b[2], b[3]);
	struct pollfd p = { m, POLLIN, 0 };
	printf("echo in raw %d\n", poll(&p, 1, 50));

	mode(1, 0);
	struct pollfd ps = { s, POLLIN | POLLOUT, 0 };
	poll(&ps, 1, 0);
	printf("slave idle in %d out %d\n", !!(ps.revents & POLLIN), !!(ps.revents & POLLOUT));
	write(m, "k", 1); usleep(20000);
	poll(&ps, 1, 0);
	int got;
	ioctl(s, FIONREAD, &got);
	printf("slave has in %d count %d\n", !!(ps.revents & POLLIN), got);
	read(s, b, 1);
	write(s, "out", 3);
	fd_set set; FD_ZERO(&set); FD_SET(m, &set);
	struct timeval tv = { 1, 0 };
	printf("select master %d\n", select(m + 1, &set, 0, 0, &tv));
	ioctl(m, FIONREAD, &got);
	printf("master has %d\n", got);
	read(m, b, sizeof b);

	printf("-- packet mode\n");
	int on = 1;
	ioctl(m, TIOCPKT, &on);
	write(s, "pk", 2);
	n = read(m, b, sizeof b);
	printf("data %d type %d [%.2s]\n", n, b[0], b + 1);
	tcflush(s, TCIOFLUSH);
	p.events = POLLIN | POLLPRI;
	if (poll(&p, 1, 100) > 0) { n = read(m, b, sizeof b); printf("after flush %d\n", n); } else printf("after flush nothing\n");
	on = 0;
	ioctl(m, TIOCPKT, &on);

	printf("-- the other end closes\n");
	write(s, "last", 4);
	close(s);
	n = read(m, b, sizeof b);
	printf("drain %d\n", n);
	n = read(m, b, sizeof b);
	printf("then %s\n", n < 0 && errno == EIO ? "EIO" : n == 0 ? "0" : "other");
	p.events = POLLIN;
	poll(&p, 1, 100);
	printf("master hup %d\n", !!(p.revents & POLLHUP));
	char *name = ptsname(m);
	s = open(name, O_RDWR | O_NOCTTY);
	printf("reopened %d\n", s >= 0);
	write(s, "again", 5);
	printf("read %d\n", (int)read(m, b, sizeof b));
	close(m);
	mode(1, 0);
	n = read(s, b, sizeof b);
	printf("slave after master closed: read %d\n", n);
	n = write(s, "x", 1);
	printf("write %s\n", n < 0 && errno == EIO ? "EIO" : "other");
	struct pollfd q = { s, POLLIN, 0 };
	poll(&q, 1, 100);
	printf("slave hup %d in %d\n", !!(q.revents & POLLHUP), !!(q.revents & POLLIN));
	return 0;
}
