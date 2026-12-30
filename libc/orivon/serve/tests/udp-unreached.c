// A server's UDP socket answers a client that has gone: Linux tells an unconnected socket nothing of it.
// covers: f:sendto f:recvfrom
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static const char *name (int e) { return e == 0 ? "ok" : e == EAGAIN ? "EAGAIN" : e == ECONNREFUSED ? "ECONNREFUSED" : e == EACCES ? "EACCES" : strerror(e); }

int main (void) {
  int s = socket(AF_INET, SOCK_DGRAM, 0), gone = socket(AF_INET, SOCK_DGRAM, 0);
  struct sockaddr_in a = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK) }, to;
  socklen_t n = sizeof to;
  bind(s, (void *) &a, sizeof a);
  bind(gone, (void *) &a, sizeof a);
  getsockname(gone, (void *) &to, &n);
  close(gone);
  usleep(200000);
  for (int i = 0; i < 4; i++) {
    errno = 0;
    ssize_t w = sendto(s, "hi", 2, 0, (void *) &to, sizeof to);
    printf("send %d: %zd %s\n", i, w, name(w < 0 ? errno : 0));
    usleep(1300000 / (i + 1));
    struct pollfd p = { .fd = s, .events = POLLIN };
    int r = poll(&p, 1, 100);
    printf("poll %d: %d %s\n", i, r, p.revents & POLLERR ? "err" : p.revents ? "in" : "quiet");
    char buf[16];
    errno = 0;
    ssize_t g = recvfrom(s, buf, sizeof buf, MSG_DONTWAIT, 0, 0);
    printf("recv %d: %zd %s\n", i, g, name(g < 0 ? errno : 0));
  }
  // A port below 1024 is nobody's either.
  to.sin_port = htons(9);
  errno = 0;
  sendto(s, "x", 1, 0, (void *) &to, sizeof to);
  usleep(300000);
  char buf[16];
  ssize_t g = recvfrom(s, buf, sizeof buf, MSG_DONTWAIT, 0, 0);
  printf("after port 9: %zd %s\n", g, name(g < 0 ? errno : 0));
  return 0;
}
