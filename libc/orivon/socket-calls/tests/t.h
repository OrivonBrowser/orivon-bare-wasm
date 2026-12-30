#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/uio.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

__attribute__((constructor)) static void unbuffered(void) { setvbuf(stdout, 0, _IOLBF, 0); }
static const char *en(int e) {
  switch (e) {
#define E(x) case x: return #x;
    E(EPERM) E(ENOENT) E(EINTR) E(EBADF) E(EAGAIN) E(ENOMEM) E(EACCES) E(EFAULT) E(EEXIST) E(ENODEV) E(EINVAL) E(EMFILE) E(ENFILE) E(ENOTTY) E(EPIPE)
    E(ENOTSOCK) E(EDESTADDRREQ) E(EMSGSIZE) E(EPROTOTYPE) E(ENOPROTOOPT) E(EPROTONOSUPPORT) E(ESOCKTNOSUPPORT) E(EOPNOTSUPP) E(EAFNOSUPPORT) E(EADDRINUSE)
    E(EADDRNOTAVAIL) E(ENETDOWN) E(ENETUNREACH) E(ECONNABORTED) E(ECONNRESET) E(ENOBUFS) E(EISCONN) E(ENOTCONN) E(ETIMEDOUT) E(ECONNREFUSED)
    E(EHOSTUNREACH) E(EALREADY) E(EINPROGRESS) E(ERANGE) E(ENXIO) E(ENOSPC) E(EDOM) E(EIO) E(EISDIR) E(ENOTDIR)
#undef E
    case 0: return "0";
  }
  static char b[16];
  snprintf(b, sizeof b, "errno %d", e);
  return b;
}
/* the value a call returned, or the name of its error */
#define R(label, expr) do { errno = 0; long r_ = (long)(expr); if (r_ < 0) printf("%s: %s\n", label, en(errno)); else printf("%s: %ld\n", label, r_); } while (0)
/* for a call whose result is a descriptor */
#define OK(label, expr) do { errno = 0; long r_ = (long)(expr); if (r_ < 0) printf("%s: %s\n", label, en(errno)); else printf("%s: ok\n", label); } while (0)

static inline struct sockaddr_in lo4(int port) {
  struct sockaddr_in a = {0};
  a.sin_family = AF_INET;
  a.sin_port = htons(port);
  a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  return a;
}
#define SA(p) ((struct sockaddr *)(p))
static inline int port_of(int fd) {
  struct sockaddr_in6 a;
  socklen_t n = sizeof a;
  if (getsockname(fd, SA(&a), &n)) return -1;
  return ntohs(a.sin6_port);
}
/* a listener on a port the system picks */
static inline int listener(int *port, int backlog) {
  int s = socket(AF_INET, SOCK_STREAM, 0);
  struct sockaddr_in a = lo4(0);
  if (bind(s, SA(&a), sizeof a) || listen(s, backlog)) { printf("listener: %s\n", en(errno)); exit(1); }
  *port = port_of(s);
  return s;
}
static inline void tcp_pair(int *client, int *server) {
  int port, l = listener(&port, 4);
  struct sockaddr_in a = lo4(port);
  *client = socket(AF_INET, SOCK_STREAM, 0);
  if (connect(*client, SA(&a), sizeof a)) { printf("connect: %s\n", en(errno)); exit(1); }
  *server = accept(l, 0, 0);
  close(l);
}
static inline int udp_bound(int *port) {
  int s = socket(AF_INET, SOCK_DGRAM, 0);
  struct sockaddr_in a = lo4(0);
  if (bind(s, SA(&a), sizeof a)) { printf("bind: %s\n", en(errno)); exit(1); }
  *port = port_of(s);
  return s;
}
static inline void msleep(int ms) { struct timespec t = {ms / 1000, (ms % 1000) * 1000000L}; while (nanosleep(&t, &t) && errno == EINTR) ; }
static inline long now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000 + t.tv_nsec / 1000000; }
/* what poll says, in words */
static inline void ev(const char *label, int fd, int want, int ms) {
  struct pollfd p = {fd, want, 0};
  int n = poll(&p, 1, ms);
  printf("%s: %d%s%s%s%s%s\n", label, n, p.revents & POLLIN ? " in" : "", p.revents & POLLOUT ? " out" : "", p.revents & POLLHUP ? " hup" : "",
         p.revents & POLLERR ? " err" : "", p.revents & POLLRDHUP ? " rdhup" : "");
}
static inline int geti(int fd, int level, int opt) {
  int v = -12345;
  socklen_t n = sizeof v;
  if (getsockopt(fd, level, opt, &v, &n)) return -errno - 100000;
  return v;
}
