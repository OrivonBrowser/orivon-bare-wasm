#include <arpa/inet.h>
#include <errno.h>
#include <net/if.h>
#include <netinet/in.h>
#include <netinet/ip.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

static const char *err(int e) {
  switch (e) { case 0: return "ok"; case EINVAL: return "EINVAL"; case ENOPROTOOPT: return "ENOPROTOOPT"; case EOPNOTSUPP: return "EOPNOTSUPP";
  case EPERM: return "EPERM"; case EFAULT: return "EFAULT"; case ENOENT: return "ENOENT"; case ENODEV: return "ENODEV"; case EADDRNOTAVAIL: return "EADDRNOTAVAIL";
  case EADDRINUSE: return "EADDRINUSE"; case EAGAIN: return "EAGAIN"; case ENOTCONN: return "ENOTCONN"; case EPROTO: return "EPROTO"; case ENOBUFS: return "ENOBUFS";
  case ENETUNREACH: return "ENETUNREACH"; case EMSGSIZE: return "EMSGSIZE"; case EAFNOSUPPORT: return "EAFNOSUPPORT"; case ECONNREFUSED: return "ECONNREFUSED"; }
  static char b[16]; snprintf(b, sizeof b, "errno%d", e); return b;
}
#define SO(n, call) do { errno = 0; int r_ = (call); printf("%s %d %s\n", n, r_ < 0 ? -1 : 0, r_ < 0 ? err(errno) : "ok"); } while (0)
static int readable(int s, int ms) { struct pollfd p = {s, POLLIN, 0}; return poll(&p, 1, ms) == 1; }
static int bound(int fam, int type, int *port) {
  int s = socket(fam, type, 0);
  struct sockaddr_storage a; socklen_t n = sizeof a;
  memset(&a, 0, sizeof a);
  if (fam == AF_INET) { struct sockaddr_in *v = (void *)&a; v->sin_family = AF_INET; v->sin_addr.s_addr = htonl(INADDR_LOOPBACK); n = sizeof *v; }
  else { struct sockaddr_in6 *v = (void *)&a; v->sin6_family = AF_INET6; v->sin6_addr = in6addr_loopback; n = sizeof *v; }
  if (bind(s, (void *)&a, n)) printf("bind %s\n", err(errno));
  n = sizeof a; getsockname(s, (void *)&a, &n);
  *port = ntohs(((struct sockaddr_in *)&a)->sin_port);
  return s;
}
static struct sockaddr_in addr4(const char *ip, int port) { struct sockaddr_in a = {0}; a.sin_family = AF_INET; a.sin_port = htons(port); inet_pton(AF_INET, ip, &a.sin_addr); return a; }
static struct sockaddr_in6 addr6(const char *ip, int port) { struct sockaddr_in6 a = {0}; a.sin6_family = AF_INET6; a.sin6_port = htons(port); inet_pton(AF_INET6, ip, &a.sin6_addr); return a; }
