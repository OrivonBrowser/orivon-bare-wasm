// build: eh
// covers: f:getaddrinfo f:freeaddrinfo f:gai_strerror f:getservbyname f:gethostbyname
// What whois does: the server by name with the service "nicname", AI_ADDRCONFIG and AI_IDN, a connection with a time limit,
// one query line and the whole answer until the server closes. The server is this program's own thread.
// flags: -pthread
#define _GNU_SOURCE
#ifndef AI_IDN
#define AI_IDN 0
#endif
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

static int l;
static void *serve(void *x) {
	for (int k = 0; k < 2; k++) {
		int c = accept(l, 0, 0);
		char q[256] = {0};
		size_t n = 0;
		while (n < sizeof q - 1 && !strchr(q, '\n')) { ssize_t r = read(c, q + n, sizeof q - 1 - n); if (r <= 0) break; n += r; }
		q[strcspn(q, "\r\n")] = 0;
		for (int i = 0; i < 200; i++) dprintf(c, "line %d for %s\r\n", i, q);
		close(c);
	}
	return x;
}
static int timed(int fd, const struct sockaddr *a, socklen_t n) {
	int fl = fcntl(fd, F_GETFL, 0);
	if (fl < 0 || fcntl(fd, F_SETFL, fl | O_NONBLOCK) < 0) return -1;
	if (connect(fd, a, n) < 0) {
		if (errno != EINPROGRESS) return -1;
		fd_set w; FD_ZERO(&w); FD_SET(fd, &w);
		struct timeval tv = {10, 0};
		if (select(fd + 1, 0, &w, 0, &tv) != 1) { errno = ETIMEDOUT; return -1; }
		int e = 0; socklen_t en = sizeof e;
		if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &e, &en) || e) { errno = e; return -1; }
	}
	return fcntl(fd, F_SETFL, fl);
}
static void query(const char *server, const char *port, const char *what) {
	struct addrinfo h = {.ai_family = AF_UNSPEC, .ai_socktype = SOCK_STREAM, .ai_flags = AI_ADDRCONFIG | AI_IDN}, *res, *ai;
	int err = getaddrinfo(server, port ? port : "nicname", &h, &res), fd = -1;
	if (err) { printf("getaddrinfo(%s): %s\n", server, gai_strerror(err)); return; }
	for (ai = res; ai; ai = ai->ai_next) {
		if ((fd = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol)) < 0) continue;
		if (timed(fd, ai->ai_addr, ai->ai_addrlen) == 0) break;
		close(fd);
	}
	freeaddrinfo(res);
	if (!ai) { printf("connect: %s\n", strerror(errno)); return; }
	FILE *f = fdopen(fd, "r+");
	fprintf(f, "%s\r\n", what);
	fflush(f);
	char line[256], last[256] = "";
	int n = 0;
	while (fgets(line, sizeof line, f)) { strcpy(last, line); n++; }
	last[strcspn(last, "\r\n")] = 0;
	printf("%d lines, last '%s', error %d\n", n, last, ferror(f));
	fclose(f);
}
int main(void) {
	signal(SIGALRM, SIG_DFL);
	alarm(20);
	struct servent *s = getservbyname("nicname", "tcp"), *w = getservbyname("whois", "tcp");
	printf("nicname %d\n", s ? ntohs(s->s_port) : -1);
	printf("whois %d %s\n", w ? ntohs(w->s_port) : -1, w ? w->s_name : "-");
	struct hostent *he = gethostbyname("localhost");
	printf("localhost %s\n", he ? inet_ntoa(*(struct in_addr *)he->h_addr_list[0]) : "-");
	l = socket(AF_INET, SOCK_STREAM, 0);
	struct sockaddr_in a = {.sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
	socklen_t n = sizeof a;
	if (bind(l, (void *)&a, n) || listen(l, 4) || getsockname(l, (void *)&a, &n)) { perror("listen"); return 1; }
	pthread_t t;
	pthread_create(&t, 0, serve, 0);
	char port[16];
	snprintf(port, sizeof port, "%d", ntohs(a.sin_port));
	query("localhost", port, "example.org");
	query("127.0.0.1", port, "-h x.example");
	pthread_join(t, 0);
	close(l);
	query("127.0.0.1", port, "nobody listens");
	query("127.0.0.1", "no-such-service", "x");
	return 0;
}
