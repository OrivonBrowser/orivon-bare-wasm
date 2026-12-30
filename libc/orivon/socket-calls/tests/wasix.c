// covers: w:sock_open w:sock_pair w:sock_bind w:sock_listen w:sock_connect w:sock_accept w:sock_accept_v2 w:sock_send w:sock_recv w:sock_send_to w:sock_recv_from w:sock_shutdown w:sock_status w:sock_addr_local w:sock_addr_peer w:sock_send_file w:resolve w:sock_get_opt_flag w:sock_set_opt_flag w:sock_get_opt_size w:sock_set_opt_size w:sock_get_opt_time w:sock_set_opt_time
// linux: no, WASIX calls, which no Linux has
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <wasi/api_wasi.h>
#include <wasi/api_wasix.h>

#define T(label, e) printf("%s: %d\n", label, (int)(e))

static __wasi_addr_port_t lo(int port) {
  __wasi_addr_port_t a;
  memset(&a, 0, sizeof a);
  a.tag = __WASI_ADDRESS_FAMILY_INET4;
  a.u.inet4.port = port;
  a.u.inet4.addr.n0 = 127;
  a.u.inet4.addr.h1 = 1;
  return a;
}
// As under Wasmer, a port is read in the machine's order and written in the network's.
static int port_of_(const __wasi_addr_port_t *a) { return __builtin_bswap16(a->u.inet4.port); }
static void show(const char *label, const __wasi_addr_port_t *a, int port) {
  printf("%s: family %d address %d.%d.%d.%d port is %s\n", label, a->tag, a->u.inet4.addr.n0, a->u.inet4.addr.n1, a->u.inet4.addr.h0, a->u.inet4.addr.h1,
         port_of_(a) == 0 ? "zero" : port_of_(a) == port ? "expected" : "other");
}
static int status(__wasi_fd_t fd) {
  __wasi_sock_status_t s = 99;
  int e = __wasi_sock_status(fd, &s);
  return e ? -e : s;
}
static void transfer(const char *label, __wasi_fd_t from, __wasi_fd_t to, const char *text) {
  char buf[64] = {0};
  __wasi_ciovec_t out = {(const uint8_t *)text, strlen(text)};
  __wasi_iovec_t in = {(uint8_t *)buf, sizeof buf - 1};
  __wasi_size_t n = 0, m = 0;
  __wasi_roflags_t flags = 9;
  int e = __wasi_sock_send(from, &out, 1, 0, &n);
  int f = __wasi_sock_recv(to, &in, 1, 0, &m, &flags);
  printf("%s: send %d %u recv %d %u flags %d '%s'\n", label, e, (unsigned)n, f, (unsigned)m, flags, buf);
}

int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  __wasi_fd_t l, c, s, u, v, x;
  T("open listener", __wasi_sock_open(__WASI_ADDRESS_FAMILY_INET4, __WASI_SOCK_TYPE_SOCKET_STREAM, __WASI_SOCK_PROTO_TCP, &l));
  T("open raw", __wasi_sock_open(__WASI_ADDRESS_FAMILY_INET4, __WASI_SOCK_TYPE_SOCKET_RAW, __WASI_SOCK_PROTO_ICMP, &x));
  T("open unspec", __wasi_sock_open(__WASI_ADDRESS_FAMILY_UNSPEC, __WASI_SOCK_TYPE_SOCKET_STREAM, 0, &x));
  T("status new", status(l));
  __wasi_addr_port_t any = lo(0), where, peer;
  T("bind", __wasi_sock_bind(l, &any));
  T("local", __wasi_sock_addr_local(l, &where));
  int port = port_of_(&where);
  show("bound", &where, port);
  __wasi_addr_port_t foreign = lo(0);
  foreign.u.inet4.addr.n0 = 192; foreign.u.inet4.addr.n1 = 0; foreign.u.inet4.addr.h0 = 2; foreign.u.inet4.addr.h1 = 9;
  __wasi_fd_t f;
  __wasi_sock_open(__WASI_ADDRESS_FAMILY_INET4, __WASI_SOCK_TYPE_SOCKET_STREAM, 0, &f);
  T("bind elsewhere", __wasi_sock_bind(f, &foreign));
  T("peer of unconnected", __wasi_sock_addr_peer(f, &peer));
  T("listen", __wasi_sock_listen(l, 4));
  T("status listening", status(l));
  __wasi_bool_t flag = 9;
  T("get listening", __wasi_sock_get_opt_flag(l, __WASI_SOCK_OPTION_LISTENING, &flag));
  printf("listening %d\n", flag);

  __wasi_sock_open(__WASI_ADDRESS_FAMILY_INET4, __WASI_SOCK_TYPE_SOCKET_STREAM, __WASI_SOCK_PROTO_TCP, &c);
  __wasi_addr_port_t to = lo(port), from;
  T("connect", __wasi_sock_connect(c, &to));
  T("status connected", status(c));
  T("accept_v2", __wasi_sock_accept_v2(l, 0, &s, &from));
  __wasi_sock_addr_local(c, &where);
  int client = port_of_(&where);
  show("accepted from", &from, client);
  __wasi_sock_addr_peer(c, &peer);
  show("client's peer", &peer, port);
  __wasi_sock_addr_local(s, &where);
  show("server's local", &where, port);
  __wasi_sock_addr_peer(s, &peer);
  show("server's peer", &peer, client);
  transfer("to server", c, s, "over wasix");
  transfer("to client", s, c, "and back");

  __wasi_bool_t on = 0;
  T("set nodelay", __wasi_sock_set_opt_flag(c, __WASI_SOCK_OPTION_NO_DELAY, 1));
  __wasi_sock_get_opt_flag(c, __WASI_SOCK_OPTION_NO_DELAY, &on);
  printf("nodelay %d\n", on);
  T("set keepalive", __wasi_sock_set_opt_flag(c, __WASI_SOCK_OPTION_KEEP_ALIVE, 1));
  on = 0; __wasi_sock_get_opt_flag(c, __WASI_SOCK_OPTION_KEEP_ALIVE, &on); printf("keepalive %d\n", on);
  T("set broadcast", __wasi_sock_set_opt_flag(c, __WASI_SOCK_OPTION_BROADCAST, 1));
  on = 0; __wasi_sock_get_opt_flag(c, __WASI_SOCK_OPTION_BROADCAST, &on); printf("broadcast %d\n", on);
  T("bad option", __wasi_sock_set_opt_flag(c, 200, 1));
  T("bad fd", __wasi_sock_get_opt_flag(999, __WASI_SOCK_OPTION_NO_DELAY, &on));
  __wasi_filesize_t size = 0;
  T("set sndbuf", __wasi_sock_set_opt_size(c, __WASI_SOCK_OPTION_SEND_BUF_SIZE, 40000));
  __wasi_sock_get_opt_size(c, __WASI_SOCK_OPTION_SEND_BUF_SIZE, &size);
  printf("sndbuf at least what was set %d\n", size >= 40000);
  T("set ttl", __wasi_sock_set_opt_size(c, __WASI_SOCK_OPTION_TTL, 12));
  size = 0; __wasi_sock_get_opt_size(c, __WASI_SOCK_OPTION_TTL, &size); printf("ttl %d\n", (int)size);
  size = 0; __wasi_sock_get_opt_size(c, __WASI_SOCK_OPTION_TYPE, &size); printf("type %d\n", (int)size);
  size = 0; __wasi_sock_get_opt_size(c, __WASI_SOCK_OPTION_PROTO, &size); printf("proto %d\n", (int)size);
  __wasi_option_timestamp_t t, got;
  memset(&t, 0, sizeof t); t.tag = 1; t.u.some = 150000000;
  T("set recv timeout", __wasi_sock_set_opt_time(c, __WASI_SOCK_OPTION_RECV_TIMEOUT, &t));
  memset(&got, 0, sizeof got);
  T("get recv timeout", __wasi_sock_get_opt_time(c, __WASI_SOCK_OPTION_RECV_TIMEOUT, &got));
  printf("timeout %d %llu\n", got.tag, (unsigned long long)got.u.some);
  { char b[4]; __wasi_iovec_t in = {(uint8_t *)b, 4}; __wasi_size_t m; __wasi_roflags_t fl; T("recv after timeout", __wasi_sock_recv(c, &in, 1, 0, &m, &fl)); }
  t.tag = 0;
  T("clear timeout", __wasi_sock_set_opt_time(c, __WASI_SOCK_OPTION_RECV_TIMEOUT, &t));
  __wasi_sock_get_opt_time(c, __WASI_SOCK_OPTION_RECV_TIMEOUT, &got); printf("timeout none %d\n", got.tag == 0);

  /* a file into a socket */
  int file = open("w.txt", O_CREAT | O_RDWR | O_TRUNC, 0600);
  write(file, "0123456789abcdef", 16);
  __wasi_filesize_t sent = 0;
  T("send_file", __wasi_sock_send_file(c, file, 4, 8, &sent));
  { char b[32] = {0}; __wasi_iovec_t in = {(uint8_t *)b, 31}; __wasi_size_t m = 0; __wasi_roflags_t fl; __wasi_sock_recv(s, &in, 1, 0, &m, &fl); printf("sent %d got %u '%s' position %ld\n", (int)sent, (unsigned)m, b, (long)lseek(file, 0, SEEK_CUR)); }
  T("send_file past the end", __wasi_sock_send_file(c, file, 100, 8, &sent));
  printf("sent %d\n", (int)sent);
  unlink("w.txt");

  T("shutdown", __wasi_sock_shutdown(c, __WASI_SDFLAGS_WR));
  { char b[4]; __wasi_iovec_t in = {(uint8_t *)b, 4}; __wasi_size_t m = 9; __wasi_roflags_t fl; int e = __wasi_sock_recv(s, &in, 1, 0, &m, &fl); printf("peer sees end: %d %u\n", e, (unsigned)m); }
  T("shutdown listener-less", __wasi_sock_shutdown(f, __WASI_SDFLAGS_WR));

  /* datagrams */
  __wasi_sock_open(__WASI_ADDRESS_FAMILY_INET4, __WASI_SOCK_TYPE_SOCKET_DGRAM, __WASI_SOCK_PROTO_UDP, &u);
  __wasi_sock_open(__WASI_ADDRESS_FAMILY_INET4, __WASI_SOCK_TYPE_SOCKET_DGRAM, 0, &v);
  __wasi_sock_bind(u, &any);
  __wasi_sock_bind(v, &any);
  __wasi_sock_addr_local(v, &where);
  int vport = port_of_(&where);
  __wasi_sock_addr_local(u, &where);
  int uport = port_of_(&where);
  __wasi_addr_port_t tov = lo(vport);
  __wasi_ciovec_t out = {(const uint8_t *)"datagram", 8};
  __wasi_size_t n = 0;
  T("send_to", __wasi_sock_send_to(u, &out, 1, 0, &tov, &n));
  char b[32] = {0};
  __wasi_iovec_t in = {(uint8_t *)b, 31};
  __wasi_roflags_t fl = 0;
  __wasi_size_t m = 0;
  __wasi_addr_port_t who;
  T("recv_from", __wasi_sock_recv_from(v, &in, 1, 0, &m, &fl, &who));
  printf("got %u '%s' flags %d\n", (unsigned)m, b, fl);
  show("from", &who, uport);

  /* a pair */
  __wasi_fd_t p, q;
  T("pair", __wasi_sock_pair(__WASI_ADDRESS_FAMILY_UNIX, __WASI_SOCK_TYPE_SOCKET_STREAM, 0, &p, &q));
  transfer("through the pair", p, q, "pair");
  __wasi_bool_t nb;
  T("pair inet", __wasi_sock_pair(__WASI_ADDRESS_FAMILY_INET4, __WASI_SOCK_TYPE_SOCKET_STREAM, 0, &p, &q));

  /* names */
  __wasi_addr_ip_t addrs[4];
  __wasi_size_t count = 0;
  T("resolve localhost", __wasi_resolve("localhost", 80, addrs, 4, &count));
  printf("count at least one %d family %d first %d.%d.%d.%d\n", count >= 1, addrs[0].tag, addrs[0].u.inet4.n0, addrs[0].u.inet4.n1, addrs[0].u.inet4.h0, addrs[0].u.inet4.h1);
  T("resolve a literal", __wasi_resolve("10.1.2.3", 80, addrs, 4, &count));
  printf("count %u %d.%d.%d.%d\n", (unsigned)count, addrs[0].u.inet4.n0, addrs[0].u.inet4.n1, addrs[0].u.inet4.h0, addrs[0].u.inet4.h1);
  int e = __wasi_resolve("no.such.host.invalid", 80, addrs, 4, &count);
  printf("resolve a missing name fails %d\n", e != 0 || count == 0);
  return 0;
}
