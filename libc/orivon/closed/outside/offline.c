// What a computer with no network says of datagrams to another one. On Linux: unshare -n sh -c 'ip link set lo up; ./offline'; a tab of an Orivon started the same way. offline.expected is what Linux prints.
#include <arpa/inet.h>
#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

static const char *said (long r) { static char b[4][64]; static int i; char *s = b[i++ % 4]; if (r < 0) snprintf(s, 64, "%s", errno == ENETUNREACH ? "ENETUNREACH" : errno == EAGAIN ? "EAGAIN" : errno == EDESTADDRREQ ? "EDESTADDRREQ" : strerror(errno)); else snprintf(s, 64, "%ld", r); return s; }
static struct sockaddr_in at (const char *host, int port) { struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(port) }; inet_pton(AF_INET, host, &a.sin_addr); return a; }
static int error (int s) { int e = -1; socklen_t n = sizeof e; getsockopt(s, SOL_SOCKET, SO_ERROR, &e, &n); return e; }

int main (void) {
  struct sockaddr_in far = at("93.184.215.14", 9), here = at("127.0.0.1", 0); char b[8]; struct timespec from, to;
  int s = socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK, 0);
  clock_gettime(CLOCK_MONOTONIC, &from);
  for (int i = 0; i < 3; i++) printf("sendto: %s\n", said(sendto(s, "x", 1, 0, (void *)&far, sizeof far)));
  clock_gettime(CLOCK_MONOTONIC, &to); printf("%s\n", (to.tv_sec - from.tv_sec) * 1000 + (to.tv_nsec - from.tv_nsec) / 1000000 < 1000 ? "at once" : "late");
  printf("SO_ERROR %d, recv: %s\n", error(s), said(recv(s, b, sizeof b, 0)));
  struct iovec v = { "x", 1 }; struct msghdr m = { .msg_name = &far, .msg_namelen = sizeof far, .msg_iov = &v, .msg_iovlen = 1 };
  printf("sendmsg: %s\n", said(sendmsg(s, &m, 0)));
  int c = socket(AF_INET, SOCK_DGRAM, 0); printf("connect: %s\n", said(connect(c, (void *)&far, sizeof far))); printf("send: %s\n", said(send(c, "x", 1, 0)));
  int bound = socket(AF_INET, SOCK_DGRAM, 0); printf("bind: %s\n", said(bind(bound, (void *)&here, sizeof here)));
  socklen_t n = sizeof here; getsockname(bound, (void *)&here, &n);
  printf("to this computer: %s\n", said(sendto(s, "abc", 3, 0, (void *)&here, n))); struct pollfd p = { bound, POLLIN, 0 }; poll(&p, 1, 2000); printf("arrived: %s\n", said(recv(bound, b, sizeof b, MSG_DONTWAIT)));
  printf("connect to this computer: %s\n", said(connect(c, (void *)&here, n))); printf("send: %s\n", said(send(c, "abcd", 4, 0))); poll(&p, 1, 2000); printf("arrived: %s\n", said(recv(bound, b, sizeof b, MSG_DONTWAIT)));
  int t = socket(AF_INET, SOCK_STREAM, 0); printf("connect of a stream: %s\n", said(connect(t, (void *)&far, sizeof far)));
  return 0;
}
