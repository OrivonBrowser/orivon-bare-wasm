// A UDP server answers a client of its own program that has since closed its socket: nothing is told, and the server goes on.
// covers: f:sendto f:recvfrom f:bind
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static const char *name (int e) { return e == 0 ? "ok" : e == EAGAIN ? "EAGAIN" : e == ECONNREFUSED ? "ECONNREFUSED" : e == EACCES ? "EACCES" : strerror(e); }

int main (void) {
  int s = socket(AF_INET, SOCK_DGRAM, 0);
  struct sockaddr_in a = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK) }, at, from;
  socklen_t n = sizeof at;
  bind(s, (void *) &a, sizeof a);
  getsockname(s, (void *) &at, &n);
  struct timeval t = { .tv_sec = 3 };
  setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &t, sizeof t);
  for (int client = 0; client < 3; client++) {
    int c = socket(AF_INET, SOCK_DGRAM, 0);
    char buf[64];
    socklen_t fn = sizeof from;
    errno = 0;
    ssize_t w = sendto(c, "q", 1, 0, (void *) &at, sizeof at);
    printf("%d: query %zd %s\n", client, w, name(w < 0 ? errno : 0));
    ssize_t g = recvfrom(s, buf, sizeof buf, 0, (void *) &from, &fn);
    printf("%d: server got %zd %s\n", client, g, name(g < 0 ? errno : 0));
    close(c);
    for (int i = 0; i < 3; i++) {
      errno = 0;
      w = sendto(s, "answer", 6, 0, (void *) &from, sizeof from);
      printf("%d: answer %d: %zd %s\n", client, i, w, name(w < 0 ? errno : 0));
      usleep(400000);
      errno = 0;
      g = recvfrom(s, buf, sizeof buf, MSG_DONTWAIT, 0, 0);
      printf("%d: after %d: %zd %s\n", client, i, g, name(g < 0 ? errno : 0));
    }
  }
  return 0;
}
