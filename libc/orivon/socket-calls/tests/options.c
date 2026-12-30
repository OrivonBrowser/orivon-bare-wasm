// covers: f:setsockopt f:getsockopt o:SO_ACCEPTCONN o:SO_DONTROUTE o:SO_OOBINLINE o:SO_PROTOCOL o:SO_RCVBUF o:SO_SNDBUF o:SO_TYPE o:SO_BPF_EXTENSIONS o:SO_BSDCOMPAT o:SO_CNX_ADVICE o:SO_COOKIE o:SO_DEBUG o:SO_DOMAIN o:SO_MEMINFO o:SO_PEEK_OFF o:SO_MARK o:SO_GET_FILTER o:SO_REUSEPORT o:SO_BUSY_POLL o:SO_PRIORITY o:SO_INCOMING_NAPI_ID o:SO_INCOMING_CPU o:SO_BINDTODEVICE o:SO_BINDTOIFINDEX o:SO_LOCK_FILTER o:SO_MAX_PACING_RATE o:SO_NOFCS o:SO_NO_CHECK o:SO_RXQ_OVFL o:SO_SELECT_ERR_QUEUE o:SO_WIFI_STATUS o:SO_ZEROCOPY o:SO_TIMESTAMPING o:SO_TXTIME o:UDP_GRO o:UDP_NO_CHECK6_RX o:UDP_NO_CHECK6_TX o:UDP_ENCAP w:sock_get_opt_flag w:sock_set_opt_flag w:sock_get_opt_size w:sock_set_opt_size
#include "t.h"
#if __has_include(<linux/filter.h>)
#include <linux/filter.h>
#else
struct sock_filter { unsigned short code; unsigned char jt, jf; unsigned int k; };
struct sock_fprog { unsigned short len; struct sock_filter *filter; };
#endif
#if __has_include(<linux/net_tstamp.h>)
#include <linux/net_tstamp.h>
#else
struct sock_txtime { int clockid; unsigned int flags; };
#endif
#include <netinet/udp.h>

static void opt(const char *name, int fd, int level, int o, int value) {
  int before = geti(fd, level, o);
  if (before <= -100000) { printf("%s: get %s", name, en(-before - 100000)); }
  else printf("%s: %d", name, before);
  if (setsockopt(fd, level, o, &value, sizeof value)) printf(", set %s\n", en(errno));
  else { int after = geti(fd, level, o); if (after <= -100000) printf(", set %d then get %s\n", value, en(-after - 100000)); else printf(", set %d then %d\n", value, after); }
}
#define O(fd, o, v) opt(#o, fd, SOL_SOCKET, o, v)

int main(void) {
  int t = socket(AF_INET, SOCK_STREAM, 0), u = socket(AF_INET, SOCK_DGRAM, 0), v;
  socklen_t n;
  printf("-- kinds\n");
  int x = socket(AF_UNIX, SOCK_STREAM, 0);
  int all[] = {t, u, x};
  int types[] = {SOCK_STREAM, SOCK_DGRAM, SOCK_STREAM}, domains[] = {AF_INET, AF_INET, AF_UNIX};
  for (int i = 0; i < 3; i++) printf("type %d domain %d protocol %d accept %d\n", geti(all[i], SOL_SOCKET, SO_TYPE) == types[i], geti(all[i], SOL_SOCKET, SO_DOMAIN) == domains[i], geti(all[i], SOL_SOCKET, SO_PROTOCOL), geti(all[i], SOL_SOCKET, SO_ACCEPTCONN));
  R("set type", setsockopt(t, SOL_SOCKET, SO_TYPE, &(int){1}, 4));
  R("set domain", setsockopt(t, SOL_SOCKET, SO_DOMAIN, &(int){1}, 4));
  R("set protocol", setsockopt(t, SOL_SOCKET, SO_PROTOCOL, &(int){1}, 4));
  R("set error", setsockopt(t, SOL_SOCKET, SO_ERROR, &(int){1}, 4));
  R("set acceptconn", setsockopt(t, SOL_SOCKET, SO_ACCEPTCONN, &(int){1}, 4));
  R("unknown option get", geti(t, SOL_SOCKET, 4999));
  R("unknown option set", setsockopt(t, SOL_SOCKET, 4999, &(int){1}, 4));
  R("unknown level get", geti(t, 9999, 1));
  R("unknown level set", setsockopt(t, 9999, 1, &(int){1}, 4));
  R("short set", setsockopt(t, SOL_SOCKET, SO_KEEPALIVE, &(int){1}, 1));
  R("null set", setsockopt(t, SOL_SOCKET, SO_KEEPALIVE, NULL, 4));
  v = -1; n = 2;
  R("short get", getsockopt(t, SOL_SOCKET, SO_TYPE, &v, &n));
  printf("len %d low bytes %d\n", (int)n, v & 0xffff);
  R("closed fd", setsockopt(999, SOL_SOCKET, SO_KEEPALIVE, &(int){1}, 4));
  R("on a file", setsockopt(1, SOL_SOCKET, SO_KEEPALIVE, &(int){1}, 4));
  R("get on a file", geti(1, SOL_SOCKET, SO_TYPE));

  printf("-- buffers\n");
  for (int i = 0; i < 2; i++) {
    int s = i ? u : t;
    int r = geti(s, SOL_SOCKET, SO_RCVBUF), w = geti(s, SOL_SOCKET, SO_SNDBUF);
    printf("defaults positive %d %d\n", r > 4096, w > 4096);
    R("set rcv", setsockopt(s, SOL_SOCKET, SO_RCVBUF, &(int){40000}, 4));
    R("set snd", setsockopt(s, SOL_SOCKET, SO_SNDBUF, &(int){50000}, 4));
    printf("doubled %d %d\n", geti(s, SOL_SOCKET, SO_RCVBUF), geti(s, SOL_SOCKET, SO_SNDBUF));
    setsockopt(s, SOL_SOCKET, SO_RCVBUF, &(int){0}, 4);
    setsockopt(s, SOL_SOCKET, SO_SNDBUF, &(int){0}, 4);
    printf("least are positive %d %d\n", geti(s, SOL_SOCKET, SO_RCVBUF) > 0, geti(s, SOL_SOCKET, SO_SNDBUF) > 0);
    setsockopt(s, SOL_SOCKET, SO_RCVBUF, &(int){1 << 30}, 4);
    printf("most is bounded %d\n", geti(s, SOL_SOCKET, SO_RCVBUF) > 40000);
  }

  printf("-- socket level\n");
  O(t, SO_DONTROUTE, 1); O(t, SO_DONTROUTE, 0); O(t, SO_OOBINLINE, 1); O(t, SO_KEEPALIVE, 5); O(t, SO_REUSEADDR, 7); O(t, SO_REUSEPORT, 1);
  O(t, SO_DEBUG, 0); O(t, SO_BSDCOMPAT, 1); O(t, SO_BPF_EXTENSIONS, 1); O(t, SO_CNX_ADVICE, 0); O(t, SO_PEEK_OFF, 4); O(t, SO_MARK, 0); O(u, SO_NO_CHECK, 1);
  O(t, SO_PRIORITY, 3); O(t, SO_BUSY_POLL, 0); O(t, SO_INCOMING_CPU, 0); O(t, SO_INCOMING_NAPI_ID, 1); O(t, SO_RXQ_OVFL, 1); O(t, SO_SELECT_ERR_QUEUE, 1);
  O(t, SO_WIFI_STATUS, 1); O(t, SO_NOFCS, 1); O(t, SO_ZEROCOPY, 1); O(t, SO_MAX_PACING_RATE, 1000000); O(t, SO_LOCK_FILTER, 0); O(t, SO_TIMESTAMPING, 0);
  char cookie[8] = {0}, again[8] = {0}, other[8] = {0};
  n = 8; R("cookie", getsockopt(t, SOL_SOCKET, SO_COOKIE, cookie, &n)); printf("cookie len %d\n", (int)n);
  n = 8; getsockopt(t, SOL_SOCKET, SO_COOKIE, again, &n);
  n = 8; getsockopt(u, SOL_SOCKET, SO_COOKIE, other, &n);
  printf("cookie stays %d differs from another's %d\n", !memcmp(cookie, again, 8), !!memcmp(cookie, other, 8));
  unsigned int mem[16];
  n = sizeof mem; R("meminfo", getsockopt(t, SOL_SOCKET, SO_MEMINFO, mem, &n)); printf("meminfo words %d\n", (int)n / 4 >= 8);
  n = sizeof mem; R("get filter", getsockopt(t, SOL_SOCKET, SO_GET_FILTER, mem, &n)); printf("filter len %d\n", (int)n);
  char dev[32] = "x";
  n = sizeof dev; R("device", getsockopt(t, SOL_SOCKET, SO_BINDTODEVICE, dev, &n)); printf("device len %d\n", (int)n);
  R("bind to lo", setsockopt(t, SOL_SOCKET, SO_BINDTODEVICE, "lo", 2));
  memset(dev, 0, sizeof dev); n = sizeof dev; getsockopt(t, SOL_SOCKET, SO_BINDTODEVICE, dev, &n); printf("device '%s' len %d\n", dev, (int)n);
  R("to a device there is not", setsockopt(t, SOL_SOCKET, SO_BINDTODEVICE, "nosuch0", 7));
  opt("SO_BINDTOIFINDEX", u, SOL_SOCKET, SO_BINDTOIFINDEX, 1);
  struct sock_txtime tx = {CLOCK_MONOTONIC, 0};
  R("txtime", setsockopt(u, SOL_SOCKET, SO_TXTIME, &tx, sizeof tx));
  memset(&tx, 9, sizeof tx); n = sizeof tx; R("txtime get", getsockopt(u, SOL_SOCKET, SO_TXTIME, &tx, &n)); printf("clock %d flags %d\n", tx.clockid == CLOCK_MONOTONIC, tx.flags);

  printf("-- udp\n");
  opt("UDP_GRO", u, IPPROTO_UDP, UDP_GRO, 1);
  opt("UDP_NO_CHECK6_TX", u, IPPROTO_UDP, UDP_NO_CHECK6_TX, 1);
  opt("UDP_NO_CHECK6_RX", u, IPPROTO_UDP, UDP_NO_CHECK6_RX, 1);
  opt("UDP_ENCAP", u, IPPROTO_UDP, UDP_ENCAP, 0);
  R("udp option on tcp", setsockopt(t, IPPROTO_UDP, UDP_CORK, &(int){1}, 4));
  OK("tcp option on unix is refused", setsockopt(x, IPPROTO_TCP, TCP_NODELAY, &(int){1}, 4));

  printf("-- tcp\n");
  opt("NODELAY", t, IPPROTO_TCP, TCP_NODELAY, 1); opt("CORK", t, IPPROTO_TCP, TCP_CORK, 1); opt("CORK", t, IPPROTO_TCP, TCP_CORK, 0);
  opt("MAXSEG", t, IPPROTO_TCP, TCP_MAXSEG, 1000); opt("QUICKACK", t, IPPROTO_TCP, TCP_QUICKACK, 1); opt("DEFER_ACCEPT", t, IPPROTO_TCP, TCP_DEFER_ACCEPT, 0);
  opt("SYNCNT", t, IPPROTO_TCP, TCP_SYNCNT, 3); opt("USER_TIMEOUT", t, IPPROTO_TCP, TCP_USER_TIMEOUT, 5000); opt("LINGER2", t, IPPROTO_TCP, TCP_LINGER2, 10);
  opt("WINDOW_CLAMP", t, IPPROTO_TCP, TCP_WINDOW_CLAMP, 65536); opt("FASTOPEN", t, IPPROTO_TCP, TCP_FASTOPEN, 0);
  R("idle 0", setsockopt(t, IPPROTO_TCP, TCP_KEEPIDLE, &(int){0}, 4));
  R("cnt 200", setsockopt(t, IPPROTO_TCP, TCP_KEEPCNT, &(int){200}, 4));
  char cc[16] = {0}; n = sizeof cc;
  R("congestion", getsockopt(t, IPPROTO_TCP, TCP_CONGESTION, cc, &n));
  struct tcp_info info; n = sizeof info; memset(&info, 0, sizeof info);
  R("info", getsockopt(t, IPPROTO_TCP, TCP_INFO, &info, &n));
  printf("closed state %d\n", info.tcpi_state);
  int c, s;
  tcp_pair(&c, &s);
  n = sizeof info; getsockopt(c, IPPROTO_TCP, TCP_INFO, &info, &n); printf("established state %d\n", info.tcpi_state);
  opt("NODELAY conn", c, IPPROTO_TCP, TCP_NODELAY, 1);

  printf("-- ip\n");
  opt("IP_TTL", u, IPPROTO_IP, IP_TTL, 5); opt("IP_TOS", u, IPPROTO_IP, IP_TOS, 16); opt("IP_TTL", u, IPPROTO_IP, IP_TTL, 300);
  return 0;
}
