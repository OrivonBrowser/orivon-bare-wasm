// The TCP options as a connection is made, used and closed: what TCP_INFO says of its state, the options before and after connect and on an
// accepted socket, TCP_NODELAY and TCP_CORK with the data still arriving whole, TCP_USER_TIMEOUT and keepalive beside them.
// limit: 200
// covers: o:TCP_INFO o:TCP_NODELAY o:TCP_CORK o:TCP_MAXSEG o:TCP_QUICKACK o:TCP_USER_TIMEOUT o:TCP_KEEPIDLE o:TCP_KEEPINTVL o:TCP_KEEPCNT
#include "t.h"

static void state(const char *w, int s) {
  struct tcp_info i;
  socklen_t n = sizeof i;
  memset(&i, 0, sizeof i);
  int r = getsockopt(s, IPPROTO_TCP, TCP_INFO, &i, &n);
  printf("%s info %d state %d len>=104 %d retrans %d lost %d rtt>0 %d\n", w, r, i.tcpi_state, n >= 104, i.tcpi_retransmits, (int)i.tcpi_lost, i.tcpi_rtt > 0);
}
static void opt(const char *w, int s, int o) { int v = -7; socklen_t n = 4; int r = getsockopt(s, IPPROTO_TCP, o, &v, &n); printf("%s %d %d\n", w, r, v); }
static void set(int s, int o, int v) { if (setsockopt(s, IPPROTO_TCP, o, &v, sizeof v)) printf("set %d %s\n", o, err(errno)); }

static int drain(int s, int want) {
  char b[4096]; int got = 0;
  while (got < want && readable(s, 3000)) { int n = recv(s, b, sizeof b, 0); if (n <= 0) break; got += n; }
  return got;
}

int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  int port;
  int l = bound(AF_INET, SOCK_STREAM, &port);
  state("fresh", l);
  set(l, TCP_NODELAY, 1); set(l, TCP_KEEPIDLE, 77); set(l, TCP_USER_TIMEOUT, 5000);
  SO("listen", listen(l, 4));
  state("listen", l);
  int c = socket(AF_INET, SOCK_STREAM, 0);
  set(c, TCP_CORK, 1); set(c, TCP_KEEPINTVL, 5); set(c, TCP_KEEPCNT, 3);
  struct sockaddr_in a = addr4("127.0.0.1", port);
  SO("connect", connect(c, (void *)&a, sizeof a));
  int s = accept(l, NULL, NULL);
  state("client", c); state("accepted", s);
  opt("client cork", c, TCP_CORK); opt("client keepintvl", c, TCP_KEEPINTVL); opt("client keepcnt", c, TCP_KEEPCNT);
  opt("accepted nodelay", s, TCP_NODELAY); opt("accepted keepidle", s, TCP_KEEPIDLE); opt("accepted timeout", s, TCP_USER_TIMEOUT);
  // Corked bytes leave when the cork goes; uncorked, each arrives.
  SO("send corked", send(c, "abc", 3, 0));
  set(c, TCP_CORK, 0);
  printf("got %d\n", drain(s, 3));
  set(c, TCP_CORK, 1);
  for (int i = 0; i < 100; i++) send(c, "0123456789", 10, 0);
  printf("corked, within a second got %d\n", drain(s, 1000));
  set(c, TCP_CORK, 0);
  set(c, TCP_NODELAY, 1);
  for (int i = 0; i < 100; i++) send(c, "x", 1, 0);
  printf("nodelay got %d\n", drain(s, 100));
  opt("nodelay back", c, TCP_NODELAY);
  set(c, TCP_QUICKACK, 0); opt("quickack 0", c, TCP_QUICKACK);
  set(c, TCP_QUICKACK, 1); opt("quickack 1", c, TCP_QUICKACK);
  int mss = 0; socklen_t n = 4; getsockopt(c, IPPROTO_TCP, TCP_MAXSEG, &mss, &n);
  printf("mss>=500 %d\n", mss >= 500);
  int one = 1;
  SO("keepalive", setsockopt(c, SOL_SOCKET, SO_KEEPALIVE, &one, sizeof one));
  SO("send", send(c, "k", 1, 0));
  printf("got %d\n", drain(s, 1));
  shutdown(c, SHUT_WR);
  drain(s, 1); usleep(200000);
  state("half: client", c); state("half: accepted", s);
  close(s); usleep(300000);
  state("closed by peer", c);
  int d = socket(AF_INET, SOCK_STREAM, 0);
  close(l);
  SO("connect closed", connect(d, (void *)&a, sizeof a));
  state("refused", d);
  return 0;
}
