// How a connection ends: in order, by a reset on a zero linger or with data unread, and when the other process is
// killed. And a connection from a port the program bound.
// build: fork
// covers: f:bind f:connect f:listen f:setsockopt
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

static struct sockaddr_in at(int port)
{
	struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
	return a;
}

static const char *name(int e)
{
	return e == 0 ? "ok" : e == ECONNRESET ? "ECONNRESET" : e == EADDRINUSE ? "EADDRINUSE" : strerror(e);
}

static void ending(const char *label, int fd)
{
	char buf[16];
	ssize_t n = recv(fd, buf, sizeof buf, 0);
	printf("%s: %s\n", label, n > 0 ? "data" : n == 0 ? "end" : name(errno));
}

static int pair(int server, int port, int *accepted)
{
	int c = socket(AF_INET, SOCK_STREAM, 0);
	struct sockaddr_in to = at(port);
	if (connect(c, (void *)&to, sizeof to)) printf("connect %s\n", name(errno));
	*accepted = accept(server, 0, 0);
	return c;
}

int main(void)
{
	int port = 47331, one = 1;
	int server = socket(AF_INET, SOCK_STREAM, 0);
	setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
	struct sockaddr_in here = at(port);
	if (bind(server, (void *)&here, sizeof here)) printf("bind %s\n", name(errno));
	listen(server, 8);
	int a, c = pair(server, port, &a);
	close(c);
	ending("closed", a);
	close(a);

	c = pair(server, port, &a);
	struct linger zero = { .l_onoff = 1, .l_linger = 0 };
	printf("linger %s\n", name(setsockopt(c, SOL_SOCKET, SO_LINGER, &zero, sizeof zero) ? errno : 0));
	close(c);
	usleep(100000);
	ending("closed with linger zero", a);
	close(a);

	c = pair(server, port, &a);
	send(a, "unread", 6, 0);
	usleep(100000);
	close(c);
	usleep(100000);
	ending("closed with data unread", a);
	close(a);

	c = pair(server, port, &a);
	int child = fork();
	if (!child) {
		close(a);
		for (;;) pause();
	}
	close(c);
	usleep(100000);
	kill(child, SIGKILL);
	waitpid(child, 0, 0);
	ending("the only holder killed, nothing unread", a);
	close(a);

	// Two sockets hold one port with SO_REUSEADDR until one listens, and the peer sees the port bound.
	int mine = socket(AF_INET, SOCK_STREAM, 0), other = socket(AF_INET, SOCK_STREAM, 0);
	setsockopt(mine, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
	setsockopt(other, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
	struct sockaddr_in local = at(port + 1), peer, to = at(port);
	printf("bind %s\n", name(bind(mine, (void *)&local, sizeof local) ? errno : 0));
	printf("bind the same %s\n", name(bind(other, (void *)&local, sizeof local) ? errno : 0));
	printf("connect %s\n", name(connect(mine, (void *)&to, sizeof to) ? errno : 0));
	socklen_t length = sizeof peer;
	a = accept(server, (void *)&peer, &length);
	printf("peer sees the port %d\n", ntohs(peer.sin_port) == port + 1);
	printf("listen on the other %s\n", name(listen(other, 1) ? errno : 0));
	close(a);
	close(mine);
	close(other);
	close(server);
	return 0;
}
