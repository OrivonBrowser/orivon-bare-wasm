// covers: f:accept f:accept4 f:getpeername f:getsockname f:recv f:send f:shutdown f:bind f:listen f:connect w:sock_accept_v2 w:sock_bind w:sock_listen w:sock_connect w:sock_shutdown w:sock_recv w:sock_send w:sock_addr_local w:sock_addr_peer w:sock_accept
#include "t.h"

int main(void) {
  signal(SIGPIPE, SIG_IGN);
  int port, l = listener(&port, 8);
  struct sockaddr_in a = lo4(port), b, c;
  socklen_t n;
  char buf[256];

  printf("port picked: %d\n", port > 1023);
  R("listen again", listen(l, 3));
  R("SO_ACCEPTCONN", geti(l, SOL_SOCKET, SO_ACCEPTCONN));
  fcntl(l, F_SETFL, O_NONBLOCK);
  R("accept with none waiting", accept(l, 0, 0));
  ev("listener quiet", l, POLLIN, 0);
  fcntl(l, F_SETFL, 0);

  int s = socket(AF_INET, SOCK_STREAM, 0);
  R("getpeername before connect", getpeername(s, SA(&b), (n = sizeof b, &n)));
  R("send before connect", send(s, "x", 1, 0));
  R("recv before connect", recv(s, buf, 1, 0));
  R("shutdown before connect", shutdown(s, SHUT_RDWR));
  close(s);
  s = socket(AF_INET, SOCK_STREAM, 0);
  R("connect", connect(s, SA(&a), sizeof a));
  R("connect again", connect(s, SA(&a), sizeof a));
  ev("listener ready", l, POLLIN, 2000);
  n = sizeof b;
  int x = accept(l, SA(&b), &n);
  OK("accept", x);
  printf("accept address: len %d family %d loopback %d\n", (int)n, b.sin_family == AF_INET, b.sin_addr.s_addr == htonl(INADDR_LOOPBACK));
  n = sizeof c;
  R("getpeername", getpeername(s, SA(&c), &n));
  printf("peer is the listener: %d len %d\n", ntohs(c.sin_port) == port, (int)n);
  n = sizeof c;
  getsockname(s, SA(&c), &n);
  printf("accepted peer port is client's: %d\n", c.sin_port == b.sin_port);
  getsockname(x, SA(&c), &n);
  printf("accepted local port is listener's: %d\n", ntohs(c.sin_port) == port);
  getpeername(x, SA(&c), &n);
  printf("accepted peer: %d\n", c.sin_port == b.sin_port);
  n = 2; memset(&c, 0x55, sizeof c);
  R("getsockname short", getsockname(s, SA(&c), &n));
  printf("short len %d family %d rest untouched %d\n", (int)n, c.sin_family == AF_INET, ((unsigned char *)&c)[2] == 0x55);
  n = sizeof c;
  R("getsockname bad fd", getsockname(999, SA(&c), &n));
  R("getpeername a file", getpeername(1, SA(&c), &n));
  printf("accepted flags: nonblock %d cloexec %d\n", !!(fcntl(x, F_GETFL) & O_NONBLOCK), !!(fcntl(x, F_GETFD) & FD_CLOEXEC));

  R("send", send(s, "hello", 5, 0));
  memset(buf, 0, sizeof buf);
  R("recv", recv(x, buf, sizeof buf, 0));
  printf("got %s\n", buf);
  R("send zero", send(s, "", 0, 0));
  R("write", write(x, "world", 5));
  memset(buf, 0, sizeof buf);
  R("read", read(s, buf, sizeof buf));
  printf("got %s\n", buf);
  ev("quiet conn", s, POLLIN | POLLOUT, 0);

  /* half close */
  R("send last", send(s, "bye", 3, 0));
  R("shutdown wr", shutdown(s, SHUT_WR));
  R("shutdown wr again", shutdown(s, SHUT_WR));
  R("send after shut wr", send(s, "x", 1, 0));
  ev("peer sees", x, POLLIN | POLLRDHUP, 2000);
  msleep(100);
  R("recv last", recv(x, buf, sizeof buf, 0));
  R("recv end", recv(x, buf, sizeof buf, 0));
  R("recv end again", recv(x, buf, sizeof buf, 0));
  R("answer after eof", send(x, "answer", 6, 0));
  R("read answer", recv(s, buf, sizeof buf, 0));
  R("close other", close(x));
  R("eof", recv(s, buf, sizeof buf, 0));
  msleep(50);
  ev("both ended", s, POLLIN | POLLOUT | POLLRDHUP, 1000);
  R("bad how", shutdown(s, 7));
  close(s);
  R("shutdown closed", shutdown(s, SHUT_RD));
  R("shutdown a file", shutdown(1, SHUT_RD));

  /* SHUT_RD wakes a reader and ends reading */
  int cc, ss;
  tcp_pair(&cc, &ss);
  R("shutdown rd", shutdown(cc, SHUT_RD));
  R("recv after shut rd", recv(cc, buf, 4, 0));
  R("can still send", send(cc, "abc", 3, 0));
  R("peer reads", recv(ss, buf, 8, 0));
  R("shutdown rdwr", shutdown(cc, SHUT_RDWR));
  R("peer eof", recv(ss, buf, 8, 0));
  close(cc); close(ss);

  /* writing to a peer that has closed: the first send goes, a later one fails */
  tcp_pair(&cc, &ss);
  close(ss);
  msleep(100);
  R("first send to a closed peer", send(cc, "a", 1, MSG_NOSIGNAL));
  msleep(200);
  R("second send", send(cc, "b", 1, MSG_NOSIGNAL));
  R("third send", send(cc, "c", 1, MSG_NOSIGNAL));
  close(cc);

  /* accept4 */
  s = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
  printf("socket flags: %d %d\n", !!(fcntl(s, F_GETFL) & O_NONBLOCK), !!(fcntl(s, F_GETFD) & FD_CLOEXEC));
  fcntl(s, F_SETFL, 0);
  connect(s, SA(&a), sizeof a);
  R("accept4 bad flag", accept4(l, 0, 0, 0x10000000));
  x = accept4(l, 0, 0, SOCK_NONBLOCK | SOCK_CLOEXEC);
  OK("accept4", x);
  printf("accept4 flags: %d %d\n", !!(fcntl(x, F_GETFL) & O_NONBLOCK), !!(fcntl(x, F_GETFD) & FD_CLOEXEC));
  R("nonblock recv", recv(x, buf, 1, 0));
  close(x); close(s);

  /* errors of accept and listen */
  s = socket(AF_INET, SOCK_STREAM, 0);
  R("accept without listen", accept(s, 0, 0));
  int u = socket(AF_INET, SOCK_DGRAM, 0);
  R("listen on udp", listen(u, 1));
  R("accept on udp", accept(u, 0, 0));
  R("listen on a file", listen(1, 1));
  R("accept bad fd", accept(999, 0, 0));
  close(u);

  /* bind errors */
  struct sockaddr_in z = lo4(port);
  R("bind a port in use", bind(s, SA(&z), sizeof z));
  z.sin_port = 0;
  R("bind short", bind(s, SA(&z), 4));
  R("bind any port", bind(s, SA(&z), sizeof z));
  R("bind twice", bind(s, SA(&z), sizeof z));
  close(s);
  s = socket(AF_INET, SOCK_STREAM, 0);
  inet_pton(AF_INET, "203.0.113.9", &z.sin_addr);
  R("bind a foreign address", bind(s, SA(&z), sizeof z));
  struct sockaddr_in6 wrong = {0};
  wrong.sin6_family = AF_INET6;
  R("bind wrong family", bind(s, SA(&wrong), sizeof wrong));
  close(s);
  R("bind closed", bind(s, SA(&z), sizeof z));

  /* listen without bind picks a port; port 0 bind has a port at once */
  s = socket(AF_INET, SOCK_STREAM, 0);
  R("listen unbound", listen(s, 1));
  printf("has a port: %d\n", port_of(s) > 0);
  close(s);
  s = socket(AF_INET, SOCK_STREAM, 0);
  z = lo4(0);
  bind(s, SA(&z), sizeof z);
  printf("bound has a port: %d\n", port_of(s) > 0);
  close(s);

  /* refused */
  close(l);
  s = socket(AF_INET, SOCK_STREAM, 0);
  R("connect refused", connect(s, SA(&a), sizeof a));
  R("getpeername after refused", getpeername(s, SA(&c), (n = sizeof c, &n)));
  close(s);
  s = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
  R("nonblocking connect", connect(s, SA(&a), sizeof a));
  ev("refused ready", s, POLLOUT, 2000);
  printf("SO_ERROR: %s\n", en(geti(s, SOL_SOCKET, SO_ERROR)));
  printf("SO_ERROR read once: %s\n", en(geti(s, SOL_SOCKET, SO_ERROR)));
  close(s);

  /* nonblocking connect that succeeds */
  l = listener(&port, 4);
  a = lo4(port);
  s = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
  R("nonblocking connect", connect(s, SA(&a), sizeof a));
  ev("ready", s, POLLOUT, 2000);
  printf("SO_ERROR: %s\n", en(geti(s, SOL_SOCKET, SO_ERROR)));
  R("connect afterwards", connect(s, SA(&a), sizeof a));
  R("and again", connect(s, SA(&a), sizeof a));
  R("recv nothing", recv(s, buf, 1, 0));
  close(s);
  x = accept(l, 0, 0);
  R("accept a client that closed", recv(x, buf, 1, 0));
  close(x); close(l);

  s = socket(AF_INET, SOCK_STREAM, 0);
  struct sockaddr_in6 six = {0};
  six.sin6_family = AF_INET6;
  six.sin6_port = htons(9);
  R("connect v6 address on v4 socket", connect(s, SA(&six), sizeof six));
  R("connect short", connect(s, SA(&a), 3));
  close(s);
  return 0;
}
