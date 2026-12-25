// A server listening on ::1 and on 127.0.0.1 at one port, as ssh's forwarding and many others do.
// linux: no, a computer without IPv6 has no ::1; on one that has it, Linux prints the recorded lines
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static int listening(int family, int port) {
	int fd = socket(family, SOCK_STREAM, 0), one = 1;
	struct sockaddr_in6 six = { .sin6_family = AF_INET6, .sin6_port = htons(port), .sin6_addr = IN6ADDR_LOOPBACK_INIT };
	struct sockaddr_in four = { .sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
	setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
	if (family == AF_INET6) setsockopt(fd, IPPROTO_IPV6, IPV6_V6ONLY, &one, sizeof one);
	int r = family == AF_INET6 ? bind(fd, (void *)&six, sizeof six) : bind(fd, (void *)&four, sizeof four);
	if (r || listen(fd, 4)) { printf("%s\n", strerror(errno)); return -1; }
	return fd;
}

static void reach(int server) {
	struct sockaddr_storage at;
	socklen_t n = sizeof at;
	getsockname(server, (void *)&at, &n);
	int c = socket(at.ss_family, SOCK_STREAM, 0);
	int r = connect(c, (void *)&at, n), a = r ? -1 : accept(server, 0, 0);
	printf("IPv%d reached %d\n", at.ss_family == AF_INET6 ? 6 : 4, a >= 0);
	close(a);
	close(c);
}

int main(void) {
	int six = listening(AF_INET6, 15871), four = listening(AF_INET, 15871);
	printf("both %d\n", six >= 0 && four >= 0);
	reach(six);
	reach(four);
	return 0;
}
