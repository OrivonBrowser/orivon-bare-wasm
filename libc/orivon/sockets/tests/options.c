// Every option a program may ask of a socket: what it reads before anything is set, what setting does, and what reads back.
// covers: f:getsockopt f:setsockopt
#include <errno.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <netinet/udp.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#define V(level, name) { level, name, #name }
struct row { int level, name; const char *text; };
static const struct row rows[] = {
  V(SOL_SOCKET, SO_ACCEPTCONN), V(SOL_SOCKET, SO_BROADCAST), V(SOL_SOCKET, SO_BSDCOMPAT), V(SOL_SOCKET, SO_DEBUG), V(SOL_SOCKET, SO_DOMAIN),
  V(SOL_SOCKET, SO_DONTROUTE), V(SOL_SOCKET, SO_ERROR), V(SOL_SOCKET, SO_KEEPALIVE), V(SOL_SOCKET, SO_MARK), V(SOL_SOCKET, SO_NO_CHECK),
  V(SOL_SOCKET, SO_OOBINLINE), V(SOL_SOCKET, SO_PASSCRED), V(SOL_SOCKET, SO_PASSSEC), V(SOL_SOCKET, SO_PEEK_OFF), V(SOL_SOCKET, SO_PRIORITY),
  V(SOL_SOCKET, SO_PROTOCOL), V(SOL_SOCKET, SO_RCVLOWAT), V(SOL_SOCKET, SO_REUSEADDR), V(SOL_SOCKET, SO_REUSEPORT), V(SOL_SOCKET, SO_RXQ_OVFL),
  V(SOL_SOCKET, SO_SELECT_ERR_QUEUE), V(SOL_SOCKET, SO_SNDLOWAT), V(SOL_SOCKET, SO_TIMESTAMP), V(SOL_SOCKET, SO_TIMESTAMPNS),
  V(SOL_SOCKET, SO_TYPE), V(SOL_SOCKET, SO_WIFI_STATUS), V(SOL_SOCKET, SO_NOFCS), V(SOL_SOCKET, SO_LOCK_FILTER), V(SOL_SOCKET, SO_MAX_PACING_RATE),
  V(SOL_SOCKET, SO_ZEROCOPY), V(SOL_SOCKET, SO_BINDTOIFINDEX), V(SOL_SOCKET, SO_TXTIME), V(SOL_SOCKET, SO_CNX_ADVICE), V(SOL_SOCKET, SO_BPF_EXTENSIONS),
  V(IPPROTO_IP, IP_TOS), V(IPPROTO_IP, IP_TTL), V(IPPROTO_IP, IP_HDRINCL), V(IPPROTO_IP, IP_RECVOPTS), V(IPPROTO_IP, IP_RETOPTS),
  V(IPPROTO_IP, IP_PKTINFO), V(IPPROTO_IP, IP_MTU_DISCOVER), V(IPPROTO_IP, IP_RECVERR), V(IPPROTO_IP, IP_RECVTTL), V(IPPROTO_IP, IP_RECVTOS),
  V(IPPROTO_IP, IP_MTU), V(IPPROTO_IP, IP_FREEBIND), V(IPPROTO_IP, IP_PASSSEC), V(IPPROTO_IP, IP_TRANSPARENT), V(IPPROTO_IP, IP_ORIGDSTADDR),
  V(IPPROTO_IP, IP_MINTTL), V(IPPROTO_IP, IP_NODEFRAG), V(IPPROTO_IP, IP_CHECKSUM), V(IPPROTO_IP, IP_BIND_ADDRESS_NO_PORT),
  V(IPPROTO_IP, IP_RECVFRAGSIZE), V(IPPROTO_IP, IP_MULTICAST_TTL), V(IPPROTO_IP, IP_MULTICAST_LOOP), V(IPPROTO_IP, IP_MULTICAST_ALL),
  V(IPPROTO_IP, IP_UNICAST_IF), V(IPPROTO_IP, IP_ROUTER_ALERT),
  V(IPPROTO_IPV6, IPV6_V6ONLY), V(IPPROTO_IPV6, IPV6_UNICAST_HOPS), V(IPPROTO_IPV6, IPV6_MULTICAST_HOPS), V(IPPROTO_IPV6, IPV6_MULTICAST_LOOP),
  V(IPPROTO_IPV6, IPV6_MULTICAST_IF), V(IPPROTO_IPV6, IPV6_MTU_DISCOVER), V(IPPROTO_IPV6, IPV6_RECVERR), V(IPPROTO_IPV6, IPV6_RECVPKTINFO),
  V(IPPROTO_IPV6, IPV6_RECVHOPLIMIT), V(IPPROTO_IPV6, IPV6_RECVTCLASS), V(IPPROTO_IPV6, IPV6_TCLASS), V(IPPROTO_IPV6, IPV6_DONTFRAG),
  V(IPPROTO_IPV6, IPV6_AUTOFLOWLABEL), V(IPPROTO_IPV6, IPV6_ADDR_PREFERENCES), V(IPPROTO_IPV6, IPV6_MINHOPCOUNT), V(IPPROTO_IPV6, IPV6_TRANSPARENT),
  V(IPPROTO_IPV6, IPV6_FREEBIND), V(IPPROTO_IPV6, IPV6_UNICAST_IF), V(IPPROTO_IPV6, IPV6_RECVFRAGSIZE), V(IPPROTO_IPV6, IPV6_RECVPATHMTU),
  V(IPPROTO_IPV6, IPV6_RECVDSTOPTS), V(IPPROTO_IPV6, IPV6_RECVHOPOPTS), V(IPPROTO_IPV6, IPV6_RECVRTHDR), V(IPPROTO_IPV6, IPV6_MULTICAST_ALL),
  V(IPPROTO_IPV6, IPV6_CHECKSUM), V(IPPROTO_IPV6, IPV6_MTU),
  V(IPPROTO_TCP, TCP_NODELAY), V(IPPROTO_TCP, TCP_MAXSEG), V(IPPROTO_TCP, TCP_CORK), V(IPPROTO_TCP, TCP_KEEPIDLE), V(IPPROTO_TCP, TCP_KEEPINTVL),
  V(IPPROTO_TCP, TCP_KEEPCNT), V(IPPROTO_TCP, TCP_SYNCNT), V(IPPROTO_TCP, TCP_LINGER2), V(IPPROTO_TCP, TCP_DEFER_ACCEPT),
  V(IPPROTO_TCP, TCP_WINDOW_CLAMP), V(IPPROTO_TCP, TCP_QUICKACK), V(IPPROTO_TCP, TCP_THIN_LINEAR_TIMEOUTS), V(IPPROTO_TCP, TCP_THIN_DUPACK),
  V(IPPROTO_TCP, TCP_USER_TIMEOUT), V(IPPROTO_TCP, TCP_FASTOPEN), V(IPPROTO_TCP, TCP_TIMESTAMP), V(IPPROTO_TCP, TCP_NOTSENT_LOWAT),
  V(IPPROTO_TCP, TCP_SAVE_SYN), V(IPPROTO_TCP, TCP_FASTOPEN_CONNECT), V(IPPROTO_TCP, TCP_FASTOPEN_NO_COOKIE), V(IPPROTO_TCP, TCP_INQ),
  V(IPPROTO_TCP, TCP_TX_DELAY), V(IPPROTO_TCP, TCP_REPAIR), V(IPPROTO_TCP, TCP_ULP),
  V(IPPROTO_UDP, UDP_CORK), V(IPPROTO_UDP, UDP_SEGMENT), V(IPPROTO_UDP, UDP_GRO), V(IPPROTO_UDP, UDP_NO_CHECK6_TX), V(IPPROTO_UDP, UDP_NO_CHECK6_RX),
};

static const char *name(int e) {
  switch (e) {
    case 0: return "ok"; case EPERM: return "EPERM"; case ENOPROTOOPT: return "ENOPROTOOPT"; case EINVAL: return "EINVAL";
    case ENOENT: return "ENOENT"; case EOPNOTSUPP: return "EOPNOTSUPP"; case EACCES: return "EACCES"; case ENODEV: return "ENODEV";
    case ENOTCONN: return "ENOTCONN"; case EDOM: return "EDOM"; case EBUSY: return "EBUSY"; case ENOTTY: return "ENOTTY";
    case EADDRNOTAVAIL: return "EADDRNOTAVAIL"; case EFAULT: return "EFAULT";
    default: return "other";
  }
}

static void show(int fd, const struct row *r) {
  unsigned char buffer[64];
  socklen_t length = sizeof buffer;
  memset(buffer, 0, sizeof buffer);
  if (getsockopt(fd, r->level, r->name, buffer, &length) < 0) { printf(" get %s", name(errno)); return; }
  int value = 0;
  memcpy(&value, buffer, length < 4 ? length : 4);
  if (r->level == SOL_SOCKET && r->name == SO_DOMAIN) value = value == AF_INET ? 4 : value == AF_UNIX ? 1 : -1;
  // A clock.
  if (r->level == IPPROTO_TCP && r->name == TCP_TIMESTAMP) value = value != 0;
  printf(" get %d/%u", value, (unsigned)length);
}

int main(void) {
  static const struct { const char *text; int family, type; } kinds[] = {
    { "tcp", AF_INET, SOCK_STREAM }, { "udp", AF_INET, SOCK_DGRAM }, { "unix", AF_UNIX, SOCK_STREAM },
  };
  for (unsigned k = 0; k < sizeof kinds / sizeof *kinds; k++) {
    for (unsigned i = 0; i < sizeof rows / sizeof *rows; i++) {
      const struct row *r = &rows[i];
      if ((r->level == IPPROTO_TCP && kinds[k].type != SOCK_STREAM) || (r->level == IPPROTO_UDP && kinds[k].type != SOCK_DGRAM)) continue;
      if (r->level == IPPROTO_IPV6) continue;
      if (kinds[k].family == AF_UNIX && r->level != SOL_SOCKET && r->name != TCP_NODELAY && r->name != IP_TTL) continue;
      int fd = socket(kinds[k].family, kinds[k].type, 0);
      if (fd < 0) { printf("%s socket %s\n", kinds[k].text, name(errno)); return 1; }
      printf("%s %s:", kinds[k].text, r->text);
      show(fd, r);
      int one = 1;
      errno = 0;
      int set = setsockopt(fd, r->level, r->name, &one, sizeof one);
      printf(" set %s", set < 0 ? name(errno) : "ok");
      show(fd, r);
      puts("");
      close(fd);
    }
  }
  // Bigger and odd values that programs set.
  int fd = socket(AF_INET, SOCK_STREAM, 0);
  static const struct { int level, name, value; } sets[] = {
    { SOL_SOCKET, SO_RCVBUF, 4096 }, { SOL_SOCKET, SO_SNDBUF, 100000 }, { SOL_SOCKET, SO_SNDBUF, 100 }, { SOL_SOCKET, SO_RCVLOWAT, 1000 },
    { IPPROTO_IP, IP_TTL, 0 }, { IPPROTO_IP, IP_TTL, 300 }, { IPPROTO_IP, IP_TOS, 0x10 }, { IPPROTO_IP, IP_MTU_DISCOVER, 2 },
    { IPPROTO_TCP, TCP_KEEPIDLE, 60 }, { IPPROTO_TCP, TCP_KEEPIDLE, 0 }, { IPPROTO_TCP, TCP_KEEPCNT, 500 }, { IPPROTO_TCP, TCP_MAXSEG, 1000 },
    { IPPROTO_TCP, TCP_LINGER2, 10 }, { IPPROTO_TCP, TCP_DEFER_ACCEPT, 5 }, { IPPROTO_TCP, TCP_USER_TIMEOUT, 5000 }, { IPPROTO_TCP, TCP_SYNCNT, 200 },
  };
  for (unsigned i = 0; i < sizeof sets / sizeof *sets; i++) {
    int set = setsockopt(fd, sets[i].level, sets[i].name, &sets[i].value, 4);
    printf("set %u %d: %s", i, sets[i].value, set < 0 ? name(errno) : "ok");
    struct row r = { sets[i].level, sets[i].name, "" };
    show(fd, &r);
    puts("");
  }
  char congestion[16] = { 0 };
  socklen_t length = sizeof congestion;
  printf("congestion get %d %u\n", getsockopt(fd, IPPROTO_TCP, TCP_CONGESTION, congestion, &length), (unsigned)length);
  printf("congestion set reno %s\n", setsockopt(fd, IPPROTO_TCP, TCP_CONGESTION, "reno", 4) ? name(errno) : "ok");
  printf("congestion set nothing %s\n", setsockopt(fd, IPPROTO_TCP, TCP_CONGESTION, "none", 4) ? name(errno) : "ok");
  printf("ulp %s\n", setsockopt(fd, IPPROTO_TCP, TCP_ULP, "tls", 3) ? name(errno) : "ok");
  struct timeval tv = { 2, 500000 };
  printf("rcvtimeo set %d", setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv));
  struct timeval back;
  length = sizeof back;
  getsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &back, &length);
  printf(" get %ld.%06ld %u\n", (long)back.tv_sec, (long)back.tv_usec, (unsigned)length);
  printf("linger set %d", setsockopt(fd, SOL_SOCKET, SO_LINGER, &(struct linger){ 1, 3 }, sizeof(struct linger)));
  struct linger lg;
  length = sizeof lg;
  getsockopt(fd, SOL_SOCKET, SO_LINGER, &lg, &length);
  printf(" get %d %d %u\n", lg.l_onoff, lg.l_linger, (unsigned)length);
  struct tcp_info info;
  length = sizeof info;
  int got = getsockopt(fd, IPPROTO_TCP, TCP_INFO, &info, &length);
  printf("info unconnected %d state %d\n", got, got ? -1 : info.tcpi_state);
  // An option no level has, and a level a socket does not have.
  int value = 1;
  printf("unknown %s\n", setsockopt(fd, SOL_SOCKET, 0x7777, &value, 4) ? name(errno) : "ok");
  printf("level %s\n", setsockopt(fd, 250, 1, &value, 4) ? name(errno) : "ok");
  printf("udp on tcp %s\n", setsockopt(fd, IPPROTO_UDP, UDP_CORK, &value, 4) ? name(errno) : "ok");
  printf("badfd %s\n", setsockopt(99, SOL_SOCKET, SO_REUSEADDR, &value, 4) ? (errno == EBADF ? "EBADF" : "other") : "ok");
  printf("not socket %s\n", setsockopt(1, SOL_SOCKET, SO_REUSEADDR, &value, 4) ? (errno == ENOTSOCK ? "ENOTSOCK" : "other") : "ok");
  return 0;
}
