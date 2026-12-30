// A connection to a loopback port where nothing listens, a closed listener of the program's own included, is refused, as on
// Linux. Needs no more than a site granted tcp connect.
// covers: w:sock_connect
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>

static void try_ (const char *label, int port) {
  int s = socket(AF_INET, SOCK_STREAM, 0); struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
  int r = connect(s, (void *)&a, sizeof a);
  printf("%s: %s\n", label, r == 0 ? "connected" : errno == ECONNREFUSED ? "refused" : errno == EACCES ? "not allowed" : "other"); close(s);
}

int main (void) {
  int s = socket(AF_INET, SOCK_STREAM, 0); struct sockaddr_in a = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
  bind(s, (void *)&a, sizeof a); listen(s, 1); socklen_t n = sizeof a; getsockname(s, (void *)&a, &n);
  try_("open", ntohs(a.sin_port)); close(s); try_("closed", ntohs(a.sin_port));
  return 0;
}
