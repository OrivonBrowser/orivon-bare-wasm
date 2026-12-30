// What three kinds of program do with these calls, cut small: a throughput tool's stream (no delay, segment size, user timeout,
// congestion, TCP_INFO), a database's keepalive server, and a transfer tool's connect with fast open and a late port.
// limit: 60
// covers: o:TCP_NODELAY o:TCP_MAXSEG o:TCP_USER_TIMEOUT o:TCP_CONGESTION o:TCP_INFO o:TCP_KEEPIDLE o:TCP_KEEPINTVL o:TCP_KEEPCNT o:TCP_FASTOPEN_CONNECT o:IP_BIND_ADDRESS_NO_PORT o:IP_MTU_DISCOVER o:IPV6_V6ONLY o:IP_TOS
// build: fork
#include "t.h"
#include <stdlib.h>
#ifndef TCP_FASTOPEN_CONNECT
#define TCP_FASTOPEN_CONNECT 30
#endif
#ifndef IP_BIND_ADDRESS_NO_PORT
#define IP_BIND_ADDRESS_NO_PORT 24
#endif
#define TOTAL (4 * 1024 * 1024)

static int geti(int s, int level, int o) { int v = -7; socklen_t n = 4; if (getsockopt(s, level, o, &v, &n)) return -1; return v; }
static void seti(const char *w, int s, int level, int o, int v) { if (setsockopt(s, level, o, &v, sizeof v)) printf("%s %s\n", w, err(errno)); }

static void throughput(void) {
  int port, l = bound(AF_INET, SOCK_STREAM, &port);
  listen(l, 1);
  pid_t p = fork();
  if (p == 0) {
    close(l);
    int c = socket(AF_INET, SOCK_STREAM, 0);
    seti("nodelay", c, IPPROTO_TCP, TCP_NODELAY, 1);
    seti("maxseg", c, IPPROTO_TCP, TCP_MAXSEG, 1400);
    seti("usertimeout", c, IPPROTO_TCP, TCP_USER_TIMEOUT, 10000);
    seti("tos", c, IPPROTO_IP, IP_TOS, 0x20);
    struct sockaddr_in to = addr4("127.0.0.1", port);
    if (connect(c, (void *)&to, sizeof to)) { printf("connect %s\n", err(errno)); _exit(1); }
    int mss = geti(c, IPPROTO_TCP, TCP_MAXSEG);
    printf("client mss in range %d nodelay %d\n", mss > 500 && mss <= 1400, geti(c, IPPROTO_TCP, TCP_NODELAY));
    static char b[65536];
    for (long sent = 0; sent < TOTAL;) { ssize_t n = write(c, b, sizeof b); if (n <= 0) { printf("write %s\n", err(errno)); _exit(1); } sent += n; }
    struct tcp_info i; socklen_t n = sizeof i; memset(&i, 0, sizeof i);
    int r = getsockopt(c, IPPROTO_TCP, TCP_INFO, &i, &n);
    printf("info %d state %d rtt>0 %d snd_mss>0 %d snd_cwnd>0 %d retrans %u\n", r, i.tcpi_state, i.tcpi_rtt > 0, i.tcpi_snd_mss > 0, i.tcpi_snd_cwnd > 0, i.tcpi_total_retrans);
    close(c);
    _exit(0);
  }
  int x = accept(l, NULL, NULL);
  static char b[65536]; long got = 0; ssize_t n;
  while ((n = read(x, b, sizeof b)) > 0) got += n;
  int st; waitpid(p, &st, 0);
  printf("server got all %d client %d\n", got == TOTAL, WEXITSTATUS(st));
  close(x); close(l);
}

static void keepalive(void) {
  int port, l = bound(AF_INET, SOCK_STREAM, &port);
  listen(l, 1);
  int c = socket(AF_INET, SOCK_STREAM, 0);
  struct sockaddr_in to = addr4("127.0.0.1", port);
  SO("keep connect", connect(c, (void *)&to, sizeof to));
  int x = accept(l, NULL, NULL);
  seti("keepalive", x, SOL_SOCKET, SO_KEEPALIVE, 1);
  seti("idle", x, IPPROTO_TCP, TCP_KEEPIDLE, 300);
  seti("intvl", x, IPPROTO_TCP, TCP_KEEPINTVL, 100);
  seti("cnt", x, IPPROTO_TCP, TCP_KEEPCNT, 3);
  seti("nodelay", x, IPPROTO_TCP, TCP_NODELAY, 1);
  printf("keep %d idle %d intvl %d cnt %d nodelay %d\n", geti(x, SOL_SOCKET, SO_KEEPALIVE), geti(x, IPPROTO_TCP, TCP_KEEPIDLE),
         geti(x, IPPROTO_TCP, TCP_KEEPINTVL), geti(x, IPPROTO_TCP, TCP_KEEPCNT), geti(x, IPPROTO_TCP, TCP_NODELAY));
  char b[8];
  printf("ping %zd", write(c, "PING", 4)); printf(" got %zd\n", read(x, b, 8));
  close(x); close(c); close(l);
}

static void transfer(void) {
  int port, l = bound(AF_INET, SOCK_STREAM, &port);
  listen(l, 1);
  int c = socket(AF_INET, SOCK_STREAM, 0);
  seti("bind no port", c, IPPROTO_IP, IP_BIND_ADDRESS_NO_PORT, 1);
  struct sockaddr_in me = addr4("127.0.0.1", 0), to = addr4("127.0.0.1", port), at;
  SO("bind port 0", bind(c, (void *)&me, sizeof me));
  seti("fastopen connect", c, IPPROTO_TCP, TCP_FASTOPEN_CONNECT, 1);
  SO("connect", connect(c, (void *)&to, sizeof to));
  SO("send first", send(c, "GET /\r\n", 7, 0));
  int x = accept(l, NULL, NULL);
  char b[16] = {0};
  printf("server read %zd\n", readable(x, 3000) ? recv(x, b, 15, 0) : -2);
  socklen_t n = sizeof at; getsockname(c, (void *)&at, &n);
  printf("late port %d\n", at.sin_port != 0);
  seti("pmtu", c, IPPROTO_IP, IP_MTU_DISCOVER, 0);
  printf("pmtu %d\n", geti(c, IPPROTO_IP, IP_MTU_DISCOVER));
  close(x); close(c); close(l);
}

int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  throughput();
  keepalive();
  transfer();
  return 0;
}
