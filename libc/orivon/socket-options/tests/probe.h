// One line a socket option and a kind of socket: what a default reads, what each value and length of setsockopt and getsockopt answers.
// Linux's own output is the oracle, so nothing here states what is expected.
#include <arpa/inet.h>
#include <errno.h>
#include <net/if.h>
#include <netinet/in.h>
#include <netinet/ip.h>
#include <netinet/tcp.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

static const char *err(int e) {
  switch (e) {
    case 0: return "ok";
    case EINVAL: return "EINVAL";
    case ENOPROTOOPT: return "ENOPROTOOPT";
    case EOPNOTSUPP: return "EOPNOTSUPP";
    case EPERM: return "EPERM";
    case EFAULT: return "EFAULT";
    case ENOENT: return "ENOENT";
    case EDOM: return "EDOM";
    case ENODEV: return "ENODEV";
    case EADDRNOTAVAIL: return "EADDRNOTAVAIL";
    case EADDRINUSE: return "EADDRINUSE";
    case ENOBUFS: return "ENOBUFS";
    case ENOTCONN: return "ENOTCONN";
    case EISCONN: return "EISCONN";
    case EBADF: return "EBADF";
    case ENOTSOCK: return "ENOTSOCK";
    case ENAMETOOLONG: return "ENAMETOOLONG";
    case ENOMEM: return "ENOMEM";
    case EAFNOSUPPORT: return "EAFNOSUPPORT";
    case ENOTSUP + 0 == EOPNOTSUPP ? -99 : ENOTSUP: return "ENOTSUP";
  }
  static char b[16];
  snprintf(b, sizeof b, "errno%d", e);
  return b;
}

static void show(int s, int level, int opt, socklen_t cap) {
  unsigned char v[300];
  memset(v, 0xee, sizeof v);
  socklen_t len = cap;
  errno = 0;
  if (getsockopt(s, level, opt, v, &len)) { printf("%s", err(errno)); return; }
  printf("%u:", (unsigned)len);
  if (len == 4) { int i; memcpy(&i, v, 4); printf("%d", i); }
  else if (len == 0) printf("-");
  else for (unsigned i = 0; i < len && i < 8; i++) printf("%02x", v[i]);
}

static void set(int s, int level, int opt, const void *p, socklen_t n) {
  errno = 0;
  if (setsockopt(s, level, opt, p, n)) printf("%s", err(errno));
  else printf("ok");
}

enum { U4, T4, U6, T6, UX };
static const char *kinds[] = {"udp4", "tcp4", "udp6", "tcp6", "unix"};
static int sock(int k) {
  if (k == UX) return socket(AF_UNIX, SOCK_STREAM, 0);
  return socket(k < U6 ? AF_INET : AF_INET6, (k & 1) ? SOCK_STREAM : SOCK_DGRAM, 0);
}

// quiet: the default is the machine's own setting (not printed), the rest is.
static void probe(const char *name, int level, int opt, int k, int quiet) {
  int s = sock(k);
  if (s < 0) { printf("%s %s nosocket %s\n", name, kinds[k], err(errno)); return; }
  printf("%s %s d=", name, kinds[k]);
  if (quiet) { socklen_t l = 4; int v; if (getsockopt(s, level, opt, &v, &l)) printf("%s", err(errno)); else printf("some"); }
  else show(s, level, opt, 64);
  static const int vals[] = {1, 0, 2, 255, 256, 100000, -1, 7};
  for (unsigned i = 0; i < sizeof vals / sizeof *vals; i++) {
    int v = vals[i];
    // Kernels differ on a negative clamp or delay, and a card of number 2 is not on every machine.
    if (v == -1 && (strstr(name, "WINDOW_CLAMP") || strstr(name, "TX_DELAY"))) continue;
    if (v == 2 && !strcmp(name, "IPV6_MULTICAST_IF")) continue;
    printf(" %d=", v);
    set(s, level, opt, &v, sizeof v);
    printf("/");
    show(s, level, opt, 64);
  }
  close(s);
  s = sock(k);
  int one[2] = {1, 1};
  static const int lens[] = {0, 1, 2, 3, 8};
  for (unsigned i = 0; i < sizeof lens / sizeof *lens; i++) {
    printf(" sl%d=", lens[i]);
    set(s, level, opt, one, lens[i]);
  }
  // A stream refuses IP_MULTICAST_IF before it looks at the pointer: not asked.
  if (!(k == T4 && !strcmp(name, "IP_MULTICAST_IF"))) {
    printf(" snull=");
    set(s, level, opt, NULL, 4);
  }
  printf(" g:");
  for (unsigned i = 0; i < sizeof lens / sizeof *lens; i++) {
    printf(" %d=", lens[i]);
    show(s, level, opt, lens[i]);
  }
  socklen_t l = 4;
  int v = 0;
  printf(" gnullv=");
  errno = 0;
  printf("%s", getsockopt(s, level, opt, NULL, &l) ? err(errno) : "ok");
  printf(" gnulll=");
  errno = 0;
  printf("%s", getsockopt(s, level, opt, &v, NULL) ? err(errno) : "ok");
  l = (socklen_t)-1;
  printf(" gneg=");
  errno = 0;
  printf("%s", getsockopt(s, level, opt, &v, &l) ? err(errno) : "ok");
  printf("\n");
  close(s);
}
