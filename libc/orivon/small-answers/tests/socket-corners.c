// covers: f:recv f:connect f:getsockname
// Two corners of a socket: a read of nothing that must not wait, and a UDP socket that gives up a port it did not name
// when it is disconnected.
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static struct sockaddr_in loopback(int port) {
  struct sockaddr_in at = { .sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
  return at;
}

static int port_of(int fd) {
  struct sockaddr_in at;
  socklen_t length = sizeof at;
  return getsockname(fd, (void *)&at, &length) ? -1 : ntohs(at.sin_port);
}

#define SAY(label, call) do { errno = 0; long got = (long)(call); \
    printf("%s: %ld%s%s\n", label, got, got < 0 ? " " : "", got < 0 ? strerror(errno) : ""); } while (0)

int main(void) {
  char room[8];
  struct sockaddr_in at = loopback(0);
  int listener = socket(AF_INET, SOCK_STREAM, 0);
  SAY("bind", bind(listener, (void *)&at, sizeof at));
  SAY("listen", listen(listener, 4));
  int port = port_of(listener);
  at = loopback(port);
  int client = socket(AF_INET, SOCK_STREAM, 0);
  SAY("connect", connect(client, (void *)&at, sizeof at));
  int served = accept(listener, 0, 0);
  SAY("recv 0 of nothing, not waiting", recv(client, room, 0, MSG_DONTWAIT));
  SAY("send", send(served, "x", 1, 0));
  usleep(100000);
  SAY("recv 0 with a byte there", recv(client, room, 0, MSG_DONTWAIT));
  SAY("recv", recv(client, room, sizeof room, 0));

  int udp = socket(AF_INET, SOCK_DGRAM, 0);
  struct sockaddr_in any = { .sin_family = AF_INET };
  SAY("udp bind to port 0", bind(udp, (void *)&any, sizeof any));
  printf("udp has a port: %d\n", port_of(udp) > 0);
  struct sockaddr_in there = loopback(9);
  SAY("udp connect", connect(udp, (void *)&there, sizeof there));
  struct sockaddr none = { .sa_family = AF_UNSPEC };
  SAY("udp disconnect", connect(udp, &none, sizeof none));
  printf("udp keeps a port: %d\n", port_of(udp) > 0);

  int chosen = socket(AF_INET, SOCK_DGRAM, 0), probe = socket(AF_INET, SOCK_DGRAM, 0);
  bind(probe, (void *)&any, sizeof any);
  int wanted = port_of(probe);
  close(probe);
  any.sin_port = htons(wanted);
  SAY("udp bind to a chosen port", bind(chosen, (void *)&any, sizeof any));
  SAY("udp connect", connect(chosen, (void *)&there, sizeof there));
  SAY("udp disconnect", connect(chosen, &none, sizeof none));
  printf("udp keeps the chosen port: %d\n", port_of(chosen) == wanted);
  return 0;
}
