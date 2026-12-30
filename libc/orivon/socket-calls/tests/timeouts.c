// covers: o:SO_RCVTIMEO o:SO_SNDTIMEO o:SO_LINGER o:SO_REUSEADDR o:SO_RCVLOWAT o:SO_SNDLOWAT o:SO_KEEPALIVE o:SO_ERROR
#include "t.h"

static void on_alarm(int s) { (void)s; }
static int late_fd;
static void *late(void *x) { msleep(150); send(late_fd, "z", 1, 0); return x; }
static void *late2(void *x) { msleep(100); send(late_fd, "cdefg", 5, 0); return x; }
static void timed(const char *label, long r, long from, int ms) {
  long took = now_ms() - from;
  printf("%s: %s %ld waited %d\n", label, r < 0 ? en(errno) : "ok", r < 0 ? 0 : r, took >= ms - 20 && took < ms + 1500);
}

int main(void) {
  signal(SIGPIPE, SIG_IGN);
  char buf[65536] = {0};
  int c, s;
  tcp_pair(&c, &s);
  struct timeval tv = {0, 200000}, got = {9, 9};
  socklen_t n = sizeof got;
  R("get rcvtimeo", getsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &got, &n));
  printf("default %ld %ld len %d\n", (long)got.tv_sec, (long)got.tv_usec, n == sizeof got);
  R("set rcvtimeo", setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv));
  n = sizeof got;
  getsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &got, &n);
  printf("reads back %ld %ld\n", (long)got.tv_sec, (long)got.tv_usec);
  long t = now_ms();
  timed("recv times out", recv(c, buf, 1, 0), t, 200);
  t = now_ms();
  timed("read times out", read(c, buf, 1), t, 200);
  pthread_t th;
  late_fd = s;
  // Far more than the data needs: a busy computer may give the other thread its turn late.
  R("long rcvtimeo", setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &(struct timeval){20, 0}, sizeof tv));
  pthread_create(&th, 0, late, 0);
  t = now_ms();
  timed("data before timeout", recv(c, buf, 1, 0), t, 150);
  pthread_join(th, 0);
  R("bad usec", setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &(struct timeval){0, 1000000}, sizeof tv));
  R("short", setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &tv, 3));
  int port, l = listener(&port, 2);
  setsockopt(l, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
  t = now_ms();
  timed("accept times out", accept(l, 0, 0), t, 200);
  close(l);

  /* a write that cannot finish */
  R("set sndtimeo", setsockopt(c, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv));
  long total = 0, r;
  t = now_ms();
  while ((r = send(c, buf, sizeof buf, 0)) > 0 && total < 200000000) total += r;
  printf("send times out: %s, after some bytes %d, under 64 MiB %d\n", r < 0 ? en(errno) : "ok", total > 0, total < (64 << 20));
  close(c); close(s);

  /* low water */
  tcp_pair(&c, &s);
  R("lowat default", geti(c, SOL_SOCKET, SO_RCVLOWAT));
  R("sndlowat default", geti(c, SOL_SOCKET, SO_SNDLOWAT));
  R("set sndlowat", setsockopt(c, SOL_SOCKET, SO_SNDLOWAT, &(int){8}, 4));
  R("set rcvlowat", setsockopt(c, SOL_SOCKET, SO_RCVLOWAT, &(int){5}, 4));
  R("lowat", geti(c, SOL_SOCKET, SO_RCVLOWAT));
  send(s, "ab", 2, 0);
  msleep(50);
  ev("below the mark", c, POLLIN, 50);
  late_fd = s;
  pthread_create(&th, 0, late2, 0);
  R("recv waits for the mark", recv(c, buf, 10, 0));
  pthread_join(th, 0);
  send(s, "x", 1, 0);
  msleep(50);
  R("dontwait ignores the mark", recv(c, buf, 10, MSG_DONTWAIT));
  send(s, "y", 1, 0);
  msleep(50);
  R("small buffer is enough", recv(c, buf, 1, 0));
  R("set lowat 0", setsockopt(c, SOL_SOCKET, SO_RCVLOWAT, &(int){0}, 4));
  R("lowat", geti(c, SOL_SOCKET, SO_RCVLOWAT));
  close(c); close(s);

  /* a signal interrupts a receive */
  tcp_pair(&c, &s);
  struct sigaction sa = {0};
  sa.sa_handler = on_alarm;
  sigaction(SIGALRM, &sa, 0);
  alarm(1);
  R("interrupted", recv(c, buf, 1, 0));
  close(c); close(s);

  /* linger */
  tcp_pair(&c, &s);
  struct linger lg = {9, 9};
  n = sizeof lg;
  getsockopt(c, SOL_SOCKET, SO_LINGER, &lg, &n);
  printf("linger default %d %d len %d\n", lg.l_onoff, lg.l_linger, (int)n);
  lg = (struct linger){1, 5};
  R("set linger", setsockopt(c, SOL_SOCKET, SO_LINGER, &lg, sizeof lg));
  lg = (struct linger){0, 0}; n = sizeof lg;
  getsockopt(c, SOL_SOCKET, SO_LINGER, &lg, &n);
  printf("linger now %d %d\n", !!lg.l_onoff, lg.l_linger);
  send(c, "kept", 4, 0);
  R("close lingering", close(c));
  msleep(50);
  R("peer reads", recv(s, buf, 10, 0));
  R("peer eof", recv(s, buf, 10, 0));
  close(s);

  tcp_pair(&c, &s);
  lg = (struct linger){1, 0};
  setsockopt(c, SOL_SOCKET, SO_LINGER, &lg, sizeof lg);
  R("close with linger 0", close(c));
  msleep(100);
  ev("peer sees a reset", s, POLLIN | POLLOUT, 1000);
  R("recv", recv(s, buf, 10, 0));
  R("recv again", recv(s, buf, 10, 0));
  R("send", send(s, "x", 1, MSG_NOSIGNAL));
  close(s);

  tcp_pair(&c, &s);
  send(s, "unread", 6, 0);
  msleep(100);
  close(c);
  msleep(100);
  R("closing with unread data resets", recv(s, buf, 10, 0));
  R("SO_ERROR after", geti(s, SOL_SOCKET, SO_ERROR));
  close(s);

  /* bind again at once */
  l = listener(&port, 2);
  struct sockaddr_in a = lo4(port);
  c = socket(AF_INET, SOCK_STREAM, 0);
  connect(c, SA(&a), sizeof a);
  s = accept(l, 0, 0);
  close(s);
  msleep(50);
  close(c);
  close(l);
  msleep(50);
  int again = socket(AF_INET, SOCK_STREAM, 0);
  R("reuseaddr default", geti(again, SOL_SOCKET, SO_REUSEADDR));
  setsockopt(again, SOL_SOCKET, SO_REUSEADDR, &(int){1}, 4);
  R("reuseaddr", geti(again, SOL_SOCKET, SO_REUSEADDR));
  close(again);
  /* a port that is listened on is refused whatever the option says */
  again = socket(AF_INET, SOCK_STREAM, 0);
  struct sockaddr_in busy = lo4(0);
  bind(again, SA(&busy), sizeof busy);
  R("listen", listen(again, 1));
  a = lo4(port_of(again));
  int third = socket(AF_INET, SOCK_STREAM, 0);
  setsockopt(third, SOL_SOCKET, SO_REUSEADDR, &(int){1}, 4);
  R("a second listener is still refused", bind(third, SA(&a), sizeof a));
  close(third); close(again);

  /* a server that restarts: both times with SO_REUSEADDR */
  int first = socket(AF_INET, SOCK_STREAM, 0);
  setsockopt(first, SOL_SOCKET, SO_REUSEADDR, &(int){1}, 4);
  struct sockaddr_in any = lo4(0);
  bind(first, SA(&any), sizeof any);
  listen(first, 2);
  any = lo4(port_of(first));
  c = socket(AF_INET, SOCK_STREAM, 0);
  connect(c, SA(&any), sizeof any);
  s = accept(first, 0, 0);
  close(s);
  msleep(50);
  close(c);
  close(first);
  msleep(50);
  first = socket(AF_INET, SOCK_STREAM, 0);
  setsockopt(first, SOL_SOCKET, SO_REUSEADDR, &(int){1}, 4);
  R("restarted server binds", bind(first, SA(&any), sizeof any));
  R("restarted server listens", listen(first, 2));
  c = socket(AF_INET, SOCK_STREAM, 0);
  R("and is reached", connect(c, SA(&any), sizeof any));
  close(c); close(first);

  /* the socket of a listener that was closed is free at once */
  l = listener(&port, 2);
  a = lo4(port);
  close(l);
  again = socket(AF_INET, SOCK_STREAM, 0);
  R("rebind a closed listener", bind(again, SA(&a), sizeof a));
  R("listen", listen(again, 1));
  c = socket(AF_INET, SOCK_STREAM, 0);
  R("connect to it", connect(c, SA(&a), sizeof a));
  close(c); close(again);

  tcp_pair(&c, &s);
  R("keepalive default", geti(c, SOL_SOCKET, SO_KEEPALIVE));
  R("set keepalive", setsockopt(c, SOL_SOCKET, SO_KEEPALIVE, &(int){1}, 4));
  R("keepalive", geti(c, SOL_SOCKET, SO_KEEPALIVE));
  R("idle", setsockopt(c, IPPROTO_TCP, TCP_KEEPIDLE, &(int){30}, 4));
  R("idle", geti(c, IPPROTO_TCP, TCP_KEEPIDLE));
  R("intvl", setsockopt(c, IPPROTO_TCP, TCP_KEEPINTVL, &(int){7}, 4));
  R("intvl", geti(c, IPPROTO_TCP, TCP_KEEPINTVL));
  R("cnt", setsockopt(c, IPPROTO_TCP, TCP_KEEPCNT, &(int){3}, 4));
  R("cnt", geti(c, IPPROTO_TCP, TCP_KEEPCNT));
  send(c, "live", 4, 0);
  R("still works", recv(s, buf, 10, 0));
  close(c); close(s);
  return 0;
}
