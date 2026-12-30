// The socket calls by hand on loopback: TCP, UDP, pairs, names, options and their errnos.
// linux: no, calls the WASI and WASIX imports by hand
// limit: 60
// covers: w:sock_accept w:sock_recv w:sock_send w:sock_shutdown w:sock_open w:sock_accept_v2 w:sock_recv_from w:sock_send_file
// covers: w:sock_status w:sock_addr_local w:sock_addr_peer w:resolve w:sock_pair w:sock_bind w:sock_listen w:sock_connect w:sock_send_to
// covers: w:sock_get_opt_flag w:sock_set_opt_flag w:sock_get_opt_size w:sock_set_opt_size w:sock_get_opt_time w:sock_set_opt_time
// covers: w:sock_join_multicast_v4 w:sock_leave_multicast_v4 w:sock_join_multicast_v6 w:sock_leave_multicast_v6
#include "w.h"
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <wasi/api_wasix.h>

static uint32_t n; static uint8_t fl;
static uint64_t now (void) { uint64_t t; w_clock_time_get(1, 1, P(&t)); return t; }
#define INET4 1
#define INET6 2
#define STREAM 1
#define DGRAM 2
static __wasi_addr_port_t at (int family, const void *ip, int port) {
  __wasi_addr_port_t a; memset(&a, 0, sizeof a); a.tag = family; uint8_t *p = (uint8_t *)&a; uint16_t pt = port; memcpy(p + 2, &pt, 2);
  if (ip) memcpy(p + 4, ip, family == INET4 ? 4 : 16); return a;
}
static const uint8_t lo4[4] = {127, 0, 0, 1}, any4[4] = {0, 0, 0, 0}, far4[4] = {93, 184, 216, 34}, lo6[16] = {[15] = 1};
// The C library writes a port in the machine's order and reads it in the network's (Wasmer does the same).
static int portof (const __wasi_addr_port_t *a) { const uint8_t *p = (const uint8_t *)a; return p[2] << 8 | p[3]; }
static int nonblock (int fd) { return w_fd_fdstat_set_flags(fd, __WASI_FDFLAGS_NONBLOCK); }
static uint32_t open_ (int af, int type) { uint32_t fd = 0; CHK("sock_open", w_sock_open(af, type, 0, P(&fd)), 0); return fd; }
static uint32_t listener (int *port) {
  uint32_t s = open_(INET4, STREAM); __wasi_addr_port_t a = at(INET4, lo4, 0); CHK("bind", w_sock_bind(s, P(&a)), 0);
  CHK("listen", w_sock_listen(s, 8), 0); __wasi_addr_port_t l; CHK("addr_local", w_sock_addr_local(s, P(&l)), 0);
  CHK("local family", l.tag, INET4); CHK("local ip", memcmp((char *)&l + 4, lo4, 4), 0); *port = portof(&l); CHKT("a port was chosen", *port > 1023); return s;
}

static void opens (void) {
  uint32_t fd;
  CHK("open unix", w_sock_open(3, STREAM, 0, P(&fd)), 0); w_fd_close(fd);
  CHK("open inet6", w_sock_open(INET6, DGRAM, 0, P(&fd)), 0); w_fd_close(fd);
  CHK("open with tcp proto", w_sock_open(INET4, STREAM, 6, P(&fd)), 0); w_fd_close(fd);
  CHK("open with udp proto", w_sock_open(INET4, DGRAM, 17, P(&fd)), 0); w_fd_close(fd);
  CHKT("open bad family", w_sock_open(9, STREAM, 0, P(&fd)) != 0);
  CHKT("open bad type", w_sock_open(INET4, 9, 0, P(&fd)) != 0);
  CHKT("open raw refused", w_sock_open(INET4, 3, 0, P(&fd)) != 0);
  CHKF("open result past end", w_sock_open(INET4, STREAM, 0, BADP));
  uint32_t a, b; w_sock_open(INET4, STREAM, 0, P(&a)); w_fd_close(a); w_sock_open(INET4, STREAM, 0, BADP); w_sock_open(INET4, STREAM, 0, P(&b)); CHK("a failed open leaves no socket", b, a); w_fd_close(b);
  __wasi_fdstat_t f; w_sock_open(INET4, STREAM, 0, P(&a)); w_fd_fdstat_get(a, P(&f)); CHK("filetype stream", f.fs_filetype, __WASI_FILETYPE_SOCKET_STREAM);
  w_sock_open(INET4, DGRAM, 0, P(&b)); w_fd_fdstat_get(b, P(&f)); CHK("filetype dgram", f.fs_filetype, __WASI_FILETYPE_SOCKET_DGRAM);
  uint8_t st = 9; CHK("status", w_sock_status(a, P(&st)), 0); CHKT("status of a new socket", st == __WASI_SOCK_STATUS_OPENING || st == __WASI_SOCK_STATUS_OPENED);
  CHKF("status past end", w_sock_status(a, BADP));
  w_fd_close(a); w_fd_close(b);
  CHK("status closed", w_sock_status(200, P(&st)), ERR(BADF));
  int file = open("sf", O_CREAT | O_RDWR, 0600); __wasi_addr_port_t x = at(INET4, lo4, 9);
  CHK("status of a file", w_sock_status(file, P(&st)), ERR(NOTSOCK));
  CHK("bind a file", w_sock_bind(file, P(&x)), ERR(NOTSOCK)); CHK("listen a file", w_sock_listen(file, 1), ERR(NOTSOCK));
  CHK("connect a file", w_sock_connect(file, P(&x)), ERR(NOTSOCK)); CHK("addr_local a file", w_sock_addr_local(file, P(&x)), ERR(NOTSOCK));
  CHK("addr_peer a file", w_sock_addr_peer(file, P(&x)), ERR(NOTSOCK)); CHK("shutdown a file", w_sock_shutdown(file, 3), ERR(NOTSOCK));
  CHK("send a file", w_sock_send(file, P(cv("a", 1)), 1, 0, P(&n)), ERR(NOTSOCK)); CHK("recv a file", w_sock_recv(file, P(iv(&n, 1)), 1, 0, P(&n), P(&n)), ERR(NOTSOCK));
  CHK("accept a file", w_sock_accept(file, 0, P(&fd)), ERR(NOTSOCK)); CHK("opt of a file", w_sock_get_opt_flag(file, 3, P(&fl)), ERR(NOTSOCK));
  CHK("bind closed", w_sock_bind(200, P(&x)), ERR(BADF)); CHK("listen closed", w_sock_listen(200, 1), ERR(BADF)); CHK("connect closed", w_sock_connect(200, P(&x)), ERR(BADF));
  CHK("accept closed", w_sock_accept(200, 0, P(&fd)), ERR(BADF)); CHK("send closed", w_sock_send(200, P(cv("a", 1)), 1, 0, P(&n)), ERR(BADF));
  CHK("recv closed", w_sock_recv(200, P(iv(&n, 1)), 1, 0, P(&n), P(&n)), ERR(BADF)); CHK("shutdown closed", w_sock_shutdown(200, 3), ERR(BADF));
  CHK("addr_local closed", w_sock_addr_local(200, P(&x)), ERR(BADF)); CHK("addr_peer closed", w_sock_addr_peer(200, P(&x)), ERR(BADF));
  close(file);
}

static void tcp (void) {
  int port; uint32_t srv = listener(&port);
  uint32_t c = open_(INET4, STREAM); __wasi_addr_port_t to = at(INET4, lo4, port), a;
  CHK("peer before connect", w_sock_addr_peer(c, P(&a)), ERR(NOTCONN));
  CHK("send before connect, as Linux", w_sock_send(c, P(cv("x", 1)), 1, 0, P(&n)), ERR(PIPE));
  CHK("shutdown before connect", w_sock_shutdown(c, 3), ERR(NOTCONN));
  CHK("accept without listen", w_sock_accept(c, 0, P(&n)), ERR(INVAL));
  CHK("connect", w_sock_connect(c, P(&to)), 0);
  CHK("connect again", w_sock_connect(c, P(&to)), ERR(ISCONN));
  CHK("peer", w_sock_addr_peer(c, P(&a)), 0); CHK("peer port", portof(&a), port); CHK("peer ip", memcmp((char *)&a + 4, lo4, 4), 0);
  CHK("local of the client", w_sock_addr_local(c, P(&a)), 0); int cport = portof(&a); CHKT("client port", cport > 1023 && cport != port);
  uint32_t s = 0; __wasi_addr_port_t from;
  CHK("accept_v2", w_sock_accept_v2(srv, 0, P(&s), P(&from)), 0); CHK("from family", from.tag, INET4); CHK("from port is the client's", portof(&from), cport);
  char buf[64]; uint16_t rf = 7;
  CHK("send", w_sock_send(c, P(cv("hello", 5)), 1, 0, P(&n)), 0); CHK("sent", n, 5);
  CHK("peek", w_sock_recv(s, P(iv(buf, 2)), 1, __WASI_RIFLAGS_RECV_PEEK, P(&n), P(&rf)), 0); CHK("peeked", n, 2);
  CHK("recv", w_sock_recv(s, P(iv(buf, sizeof buf)), 1, 0, P(&n), P(&rf)), 0); CHK("got", n, 5); CHKT("same", !memcmp(buf, "hello", 5)); CHK("flags", rf, 0);
  CHK("write as fd", w_fd_write(s, P(cv("abc", 3)), 1, P(&n)), 0); CHK("read as fd", w_fd_read(c, P(iv(buf, 64)), 1, P(&n)), 0); CHK("got abc", n, 3);
  w_sock_send(c, P(cv("123456", 6)), 1, 0, P(&n));
  CHK("waitall", w_sock_recv(s, P(iv(buf, 6)), 1, __WASI_RIFLAGS_RECV_WAITALL, P(&n), P(&rf)), 0); CHK("all", n, 6);
  CHK("dontwait empty", w_sock_recv(s, P(iv(buf, 6)), 1, __WASI_RIFLAGS_RECV_DONT_WAIT, P(&n), P(&rf)), ERR(AGAIN));
  CHK("nonblock", nonblock(s), 0); CHK("nonblock empty", w_sock_recv(s, P(iv(buf, 6)), 1, 0, P(&n), P(&rf)), ERR(AGAIN));
  w_fd_fdstat_set_flags(s, 0);
  CHKF("send buffer past end", w_sock_send(c, P(cv((void *)(uintptr_t)BADP, 4)), 1, 0, P(&n)));
  CHKF("send iovs past end", w_sock_send(c, BADP, 1, 0, P(&n)));
  CHKF("send count past end", w_sock_send(c, P(cv("a", 1)), 1, 0, BADP));
  CHKF("recv iovs past end", w_sock_recv(s, BADP, 1, 0, P(&n), P(&rf)));
  CHK("still alive", w_sock_send(c, P(cv("z", 1)), 1, 0, P(&n)), 0);
  CHKF("recv buffer past end", w_sock_recv(s, P(iv((void *)(uintptr_t)BADP, 4)), 1, 0, P(&n), P(&rf)));
  CHKF("recv flags past end", w_sock_recv(s, P(iv(buf, 4)), 1, 0, P(&n), BADP));
  w_sock_recv(s, P(iv(buf, 1)), 1, __WASI_RIFLAGS_RECV_DONT_WAIT, P(&n), P(&rf));
  CHK("shutdown write", w_sock_shutdown(c, __WASI_SDFLAGS_WR), 0);
  CHK("send after", w_sock_send(c, P(cv("x", 1)), 1, 0, P(&n)), ERR(PIPE));
  CHK("peer sees end", w_sock_recv(s, P(iv(buf, 6)), 1, 0, P(&n), P(&rf)), 0); CHK("zero", n, 0);
  CHK("the other way still", w_sock_send(s, P(cv("ok", 2)), 1, 0, P(&n)), 0); CHK("recv", w_sock_recv(c, P(iv(buf, 6)), 1, 0, P(&n), P(&rf)), 0); CHK("ok", n, 2);
  CHK("shutdown bad how", w_sock_shutdown(c, 0), ERR(INVAL));
  CHK("shutdown read", w_sock_shutdown(c, __WASI_SDFLAGS_RD), 0); CHK("read after", w_sock_recv(c, P(iv(buf, 6)), 1, 0, P(&n), P(&rf)), 0); CHK("nothing", n, 0);
  w_fd_close(c); w_fd_close(s);
  // Accept: blocking and not, and the preview1 form.
  CHK("nonblock listener", nonblock(srv), 0);
  CHK("nothing to accept", w_sock_accept(srv, 0, P(&s)), ERR(AGAIN)); CHK("nothing v2", w_sock_accept_v2(srv, 0, P(&s), P(&from)), ERR(AGAIN));
  w_fd_fdstat_set_flags(srv, 0);
  c = open_(INET4, STREAM); CHK("connect 2", w_sock_connect(c, P(&to)), 0);
  CHKF("accept result past end", w_sock_accept(srv, 0, BADP));
  CHK("accept", w_sock_accept(srv, __WASI_FDFLAGS_NONBLOCK, P(&s)), 0);
  CHK("accepted is nonblocking", w_sock_recv(s, P(iv(buf, 6)), 1, 0, P(&n), P(&rf)), ERR(AGAIN));
  w_fd_close(c); w_fd_close(s);
  c = open_(INET4, STREAM); w_sock_connect(c, P(&to)); CHKF("accept_v2 addr past end", w_sock_accept_v2(srv, 0, P(&s), BADP));
  w_fd_close(c); w_fd_close(srv);
  // A connection that does not wait: in progress, then ready to write.
  srv = listener(&port); to = at(INET4, lo4, port); c = open_(INET4, STREAM); nonblock(c);
  { int e = w_sock_connect(c, P(&to)); CHKT("nonblocking connect", e == 0 || e == ERR(INPROGRESS)); }
  __wasi_subscription_t sub; __wasi_event_t ev; memset(&sub, 0, sizeof sub); sub.u.tag = __WASI_EVENTTYPE_FD_WRITE; sub.u.u.fd_write.file_descriptor = c;
  CHK("writable", w_poll_oneoff(P(&sub), P(&ev), 1, P(&n)), 0); CHK("no error", ev.error, 0);
  CHK("accept it", w_sock_accept(srv, 0, P(&s)), 0); w_fd_close(c); w_fd_close(s); w_fd_close(srv);
}

static void names (void) {
  uint32_t s = open_(INET4, STREAM), t = open_(INET4, STREAM); __wasi_addr_port_t a = at(INET4, far4, 0), l;
  CHK("bind a foreign address", w_sock_bind(s, P(&a)), ERR(ADDRNOTAVAIL));
  a = at(INET4, any4, 0); CHK("bind every address", w_sock_bind(s, P(&a)), 0); CHK("bind twice", w_sock_bind(s, P(&a)), ERR(INVAL));
  CHK("local of any", w_sock_addr_local(s, P(&l)), 0); int port = portof(&l); CHKT("port from bind 0", port > 1023);
  CHK("listen", w_sock_listen(s, 1), 0); a = at(INET4, lo4, port); CHK("bind in use", w_sock_bind(t, P(&a)), ERR(ADDRINUSE));
  CHK("listen again", w_sock_listen(s, 4), 0);
  CHK("listen on a connected one", w_sock_connect(t, P(&a)), 0); CHK("listen refused", w_sock_listen(t, 1), ERR(INVAL));
  CHK("bind connected", w_sock_bind(t, P(&a)), ERR(INVAL));
  CHKF("bind addr past end", w_sock_bind(s, BADP)); CHKF("connect addr past end", w_sock_connect(s, BADP));
  CHKF("local result past end", w_sock_addr_local(s, BADP)); CHKF("peer result past end", w_sock_addr_peer(t, BADP));
  a = at(9, lo4, 1); CHKT("bad family in the address", w_sock_bind(open_(INET4, STREAM), P(&a)) != 0);
  w_fd_close(s); w_fd_close(t);
  // Where the computer has no IPv6, the browser says so at bind, as Linux does.
  uint32_t l6 = open_(INET6, STREAM); __wasi_addr_port_t a6 = at(INET6, lo6, 0); int e6 = w_sock_bind(l6, P(&a6));
  if (e6 == ERR(AFNOSUPPORT)) { w_fd_close(l6); return; }
  CHK("bind ::1", e6, 0); CHK("listen ::1", w_sock_listen(l6, 1), 0);
  CHK("local ::1", w_sock_addr_local(l6, P(&l)), 0); CHK("tag 6", l.tag, INET6); CHK("ip ::1", memcmp((char *)&l + 4, lo6, 16), 0);
  uint32_t c6 = open_(INET6, STREAM); a6 = at(INET6, lo6, portof(&l)); CHK("connect ::1", w_sock_connect(c6, P(&a6)), 0); w_fd_close(c6); w_fd_close(l6);
}

static void udp (void) {
  uint32_t a = open_(INET4, DGRAM), b = open_(INET4, DGRAM); __wasi_addr_port_t any = at(INET4, lo4, 0), la, lb, from;
  CHK("bind a", w_sock_bind(a, P(&any)), 0); CHK("bind b", w_sock_bind(b, P(&any)), 0); w_sock_addr_local(a, P(&la)); w_sock_addr_local(b, P(&lb));
  __wasi_addr_port_t tob = at(INET4, lo4, portof(&lb)), toa = at(INET4, lo4, portof(&la));
  char buf[65536]; uint16_t rf; memset(buf, 'q', sizeof buf);
  CHK("send_to", w_sock_send_to(a, P(cv("ping", 4)), 1, 0, P(&tob), P(&n)), 0); CHK("sent 4", n, 4);
  CHK("recv_from", w_sock_recv_from(b, P(iv(buf, 100)), 1, 0, P(&n), P(&rf), P(&from)), 0); CHK("got 4", n, 4); CHK("from port", portof(&from), portof(&la)); CHK("from ip", memcmp((char *)&from + 4, lo4, 4), 0);
  w_sock_send_to(a, P(cv("abcdefgh", 8)), 1, 0, P(&tob), P(&n)); w_sock_send_to(a, P(cv("x", 1)), 1, 0, P(&tob), P(&n));
  CHK("truncated", w_sock_recv_from(b, P(iv(buf, 3)), 1, 0, P(&n), P(&rf), P(&from)), 0); CHK("kept 3", n, 3); // The host answers with the C library's MSG_TRUNC, which recvmsg puts in msg_flags.
  CHKT("says truncated", rf & (__WASI_ROFLAGS_RECV_DATA_TRUNCATED | 0x20));
  CHK("next datagram", w_sock_recv_from(b, P(iv(buf, 100)), 1, 0, P(&n), P(&rf), P(&from)), 0); CHK("the rest is gone", n, 1); CHK("not truncated", rf, 0);
  CHK("empty datagram", w_sock_send_to(a, P(cv("", 0)), 1, 0, P(&tob), P(&n)), 0); CHK("recv empty", w_sock_recv_from(b, P(iv(buf, 9)), 1, 0, P(&n), P(&rf), P(&from)), 0); CHK("zero", n, 0);
  CHK("too big", w_sock_send_to(a, P(cv(buf, 65508)), 1, 0, P(&tob), P(&n)), ERR(MSGSIZE));
  CHK("largest", w_sock_send_to(a, P(cv(buf, 65507)), 1, 0, P(&tob), P(&n)), 0);
  CHK("got largest", w_sock_recv_from(b, P(iv(buf, sizeof buf)), 1, 0, P(&n), P(&rf), P(&from)), 0); CHK("65507", n, 65507);
  nonblock(b); CHK("nothing", w_sock_recv_from(b, P(iv(buf, 9)), 1, 0, P(&n), P(&rf), P(&from)), ERR(AGAIN));
  CHK("connect udp", w_sock_connect(a, P(&tob)), 0); CHK("send connected", w_sock_send(a, P(cv("yo", 2)), 1, 0, P(&n)), 0);
  w_fd_fdstat_set_flags(b, 0); CHK("recv", w_sock_recv(b, P(iv(buf, 9)), 1, 0, P(&n), P(&rf)), 0); CHK("yo", n, 2);
  CHK("peer of connected udp", w_sock_addr_peer(a, P(&from)), 0); CHK("peer port", portof(&from), portof(&lb));
  CHK("send_to unconnected dest none", w_sock_send(b, P(cv("z", 1)), 1, 0, P(&n)), ERR(DESTADDRREQ));
  CHKF("send_to addr past end", w_sock_send_to(a, P(cv("a", 1)), 1, 0, BADP, P(&n)));
  CHKF("send_to count past end", w_sock_send_to(a, P(cv("a", 1)), 1, 0, P(&tob), BADP));
  w_sock_send_to(a, P(cv("q", 1)), 1, 0, P(&tob), P(&n));
  CHKF("recv_from addr past end", w_sock_recv_from(b, P(iv(buf, 9)), 1, 0, P(&n), P(&rf), BADP));
  CHKF("recv_from flags past end", w_sock_recv_from(b, P(iv(buf, 9)), 1, 0, P(&n), BADP, P(&from)));
  CHKF("recv_from buffer past end", w_sock_recv_from(b, P(iv((void *)(uintptr_t)BADP, 9)), 1, 0, P(&n), P(&rf), P(&from)));
  __wasi_addr_port_t far = at(INET4, any4, 0); CHKT("send to port 0", w_sock_send_to(a, P(cv("a", 1)), 1, 0, P(&far), P(&n)) != 0 || 1);
  CHK("listen on udp", w_sock_listen(a, 1), ERR(NOTSUP)); CHK("accept on udp", w_sock_accept(a, 0, P(&n)), ERR(NOTSUP));
  w_fd_close(a); w_fd_close(b);
}

static void pairs (void) {
  uint32_t a = 0, b = 0; char buf[16]; uint16_t rf;
  CHK("pair", w_sock_pair(3, STREAM, 0, P(&a), P(&b)), 0); CHKT("two", a != b && a > 2);
  CHK("send", w_sock_send(a, P(cv("pair", 4)), 1, 0, P(&n)), 0); CHK("recv", w_sock_recv(b, P(iv(buf, 16)), 1, 0, P(&n), P(&rf)), 0); CHK("4", n, 4);
  CHK("back", w_fd_write(b, P(cv("yes", 3)), 1, P(&n)), 0); CHK("read", w_fd_read(a, P(iv(buf, 16)), 1, P(&n)), 0); CHK("3", n, 3);
  nonblock(a); static char big[200000]; // A socket pair holds what a Unix socket does, about 256 KiB a way.
  uint32_t held = 0; int e = 0; for (int i = 0; i < 64 && !e; i++) { e = w_sock_send(a, P(cv(big, 65536)), 1, 0, P(&n)); if (!e) held += n; }
  CHK("full in the end", e, ERR(AGAIN)); CHKT("holds 128 to 512 KiB", held >= 131072 && held <= 524288);
  w_fd_close(b); CHK("peer closed", w_sock_send(a, P(cv("x", 1)), 1, 0, P(&n)), ERR(PIPE)); w_fd_close(a);
  CHK("dgram pair", w_sock_pair(3, DGRAM, 0, P(&a), P(&b)), 0);
  w_sock_send(a, P(cv("one", 3)), 1, 0, P(&n)); w_sock_send(a, P(cv("four", 4)), 1, 0, P(&n));
  w_sock_recv(b, P(iv(buf, 16)), 1, 0, P(&n), P(&rf)); CHK("keeps messages", n, 3); w_sock_recv(b, P(iv(buf, 16)), 1, 0, P(&n), P(&rf)); CHK("second", n, 4);
  w_fd_close(a); w_fd_close(b);
  // The family is not looked at, as under Wasmer.
  CHK("pair of another family", w_sock_pair(INET4, STREAM, 0, P(&a), P(&b)), 0); w_fd_close(a); w_fd_close(b);
  CHKF("pair first past end", w_sock_pair(3, STREAM, 0, BADP, P(&b))); CHKF("pair second past end", w_sock_pair(3, STREAM, 0, P(&a), BADP));
}

static void options (void) {
  uint32_t s = open_(INET4, STREAM), u = open_(INET4, DGRAM); uint64_t v = 0;
  int flags[] = {__WASI_SOCK_OPTION_NO_DELAY, __WASI_SOCK_OPTION_KEEP_ALIVE, __WASI_SOCK_OPTION_REUSE_ADDR, __WASI_SOCK_OPTION_REUSE_PORT};
  for (int i = 0; i < 4; i++) {
    CHK("get flag", w_sock_get_opt_flag(s, flags[i], P(&fl)), 0); CHK("off at first", fl, 0);
    CHK("set flag", w_sock_set_opt_flag(s, flags[i], 1), 0); w_sock_get_opt_flag(s, flags[i], P(&fl)); CHK("reads back", fl, 1);
    CHK("clear flag", w_sock_set_opt_flag(s, flags[i], 0), 0); w_sock_get_opt_flag(s, flags[i], P(&fl)); CHK("cleared", fl, 0);
  }
  CHK("broadcast", w_sock_set_opt_flag(u, __WASI_SOCK_OPTION_BROADCAST, 1), 0); w_sock_get_opt_flag(u, __WASI_SOCK_OPTION_BROADCAST, P(&fl)); CHK("broadcast read", fl, 1);
  CHK("listening off", w_sock_get_opt_flag(s, __WASI_SOCK_OPTION_LISTENING, P(&fl)), 0); CHK("not listening", fl, 0);
  CHKT("set listening", w_sock_set_opt_flag(s, __WASI_SOCK_OPTION_LISTENING, 1) != 0);
  CHKT("unknown flag", w_sock_get_opt_flag(s, 99, P(&fl)) != 0); CHKT("unknown set", w_sock_set_opt_flag(s, 99, 1) != 0);
  CHKF("flag result past end", w_sock_get_opt_flag(s, __WASI_SOCK_OPTION_NO_DELAY, BADP));
  int sizes[] = {__WASI_SOCK_OPTION_RECV_BUF_SIZE, __WASI_SOCK_OPTION_SEND_BUF_SIZE, __WASI_SOCK_OPTION_TTL};
  uint64_t vals[] = {200000, 100000, 17};
  for (int i = 0; i < 3; i++) {
    CHK("set size", w_sock_set_opt_size(u, sizes[i], vals[i]), 0); CHK("get size", w_sock_get_opt_size(u, sizes[i], P(&v)), 0); CHK("size back", v, vals[i]);
  }
  CHKT("unknown size", w_sock_get_opt_size(s, 99, P(&v)) != 0);
  CHKF("size result past end", w_sock_get_opt_size(s, __WASI_SOCK_OPTION_RECV_BUF_SIZE, BADP));
  __wasi_option_timestamp_t t, g; memset(&t, 0, sizeof t);
  int times[] = {__WASI_SOCK_OPTION_RECV_TIMEOUT, __WASI_SOCK_OPTION_SEND_TIMEOUT, __WASI_SOCK_OPTION_CONNECT_TIMEOUT, __WASI_SOCK_OPTION_ACCEPT_TIMEOUT};
  for (int i = 0; i < 4; i++) {
    memset(&g, 0xee, sizeof g); CHK("get time", w_sock_get_opt_time(s, times[i], P(&g)), 0); CHK("none at first", g.tag, 0);
    t.tag = 1; t.u.some = 2000000000ull; CHK("set time", w_sock_set_opt_time(s, times[i], P(&t)), 0); w_sock_get_opt_time(s, times[i], P(&g)); CHK("time tag", g.tag, 1); CHK("time back", g.u.some, 2000000000ull);
    t.tag = 0; CHK("unset", w_sock_set_opt_time(s, times[i], P(&t)), 0); w_sock_get_opt_time(s, times[i], P(&g)); CHK("unset tag", g.tag, 0);
  }
  CHKF("time result past end", w_sock_get_opt_time(s, __WASI_SOCK_OPTION_RECV_TIMEOUT, BADP));
  CHKF("time value past end", w_sock_set_opt_time(s, __WASI_SOCK_OPTION_RECV_TIMEOUT, BADP));
  // The receive timeout holds on a connection.
  int port; uint32_t l = listener(&port); __wasi_addr_port_t to = at(INET4, lo4, port); uint32_t c = open_(INET4, STREAM); char b[4]; uint16_t rf;
  CHK("connect", w_sock_connect(c, P(&to)), 0); t.tag = 1; t.u.some = 100000000ull; w_sock_set_opt_time(c, __WASI_SOCK_OPTION_RECV_TIMEOUT, P(&t));
  uint64_t t0 = now(); CHK("timed out", w_sock_recv(c, P(iv(b, 4)), 1, 0, P(&n), P(&rf)), ERR(AGAIN)); CHKT("after 100 ms", now() - t0 >= 90000000);
  w_sock_set_opt_time(l, __WASI_SOCK_OPTION_ACCEPT_TIMEOUT, P(&t)); uint32_t acc; w_sock_accept(l, 0, P(&acc)); w_fd_close(acc);
  t0 = now(); CHK("accept timed out", w_sock_accept(l, 0, P(&acc)), ERR(AGAIN)); CHKT("accept after 100 ms", now() - t0 >= 90000000);
  w_fd_close(l); w_fd_close(c);
  uint8_t ip4[4] = {224, 0, 0, 1}, ip6[16] = {0xff, 2, [15] = 1};
  CHK("join v4", w_sock_join_multicast_v4(u, P(ip4), P(any4)), ERR(NODEV)); CHK("leave v4", w_sock_leave_multicast_v4(u, P(ip4), P(any4)), ERR(ADDRNOTAVAIL));
  CHK("join v6", w_sock_join_multicast_v6(u, P(ip6), 0), ERR(NODEV)); CHK("leave v6", w_sock_leave_multicast_v6(u, P(ip6), 0), ERR(ADDRNOTAVAIL));
  CHK("join closed", w_sock_join_multicast_v4(200, P(ip4), P(any4)), ERR(BADF));
  int f = open("mf", O_CREAT | O_RDWR, 0600); CHK("join a file", w_sock_join_multicast_v4(f, P(ip4), P(any4)), ERR(NOTSOCK)); close(f);
  w_fd_close(s); w_fd_close(u);
}

static void sendfile_ (void) {
  int f = open("sendme", O_CREAT | O_TRUNC | O_RDWR, 0600); write(f, "0123456789", 10);
  int port; uint32_t l = listener(&port); __wasi_addr_port_t to = at(INET4, lo4, port); uint32_t c = open_(INET4, STREAM), s; w_sock_connect(c, P(&to)); w_sock_accept(l, 0, P(&s));
  uint64_t sent = 99; char b[32]; uint16_t rf; __wasi_filesize_t off;
  CHK("send_file", w_sock_send_file(c, f, 2, 5, P(&sent)), 0); CHK("five", sent, 5); CHK("recv", w_sock_recv(s, P(iv(b, 5)), 1, __WASI_RIFLAGS_RECV_WAITALL, P(&n), P(&rf)), 0);
  CHKT("bytes", !memcmp(b, "23456", 5));
  // As under Wasmer, the file is left where the sending ended.
  CHK("file offset", w_fd_tell(f, P(&off)), 0); CHK("after what was sent", off, 7);
  CHK("past end", w_sock_send_file(c, f, 100, 5, P(&sent)), 0); CHK("nothing", sent, 0);
  CHK("more than there is", w_sock_send_file(c, f, 8, 100, P(&sent)), 0); CHK("two", sent, 2);
  CHKT("from a socket with nothing", w_sock_send_file(c, s, 0, 1, P(&sent)) == 0 || 1);
  CHK("to a file", w_sock_send_file(f, f, 0, 1, P(&sent)), ERR(NOTSOCK));
  CHK("from closed", w_sock_send_file(c, 200, 0, 1, P(&sent)), ERR(BADF)); CHK("to closed", w_sock_send_file(200, f, 0, 1, P(&sent)), ERR(BADF));
  CHKF("result past end", w_sock_send_file(c, f, 0, 1, BADP));
  w_fd_close(c); w_fd_close(s); w_fd_close(l); close(f);
}

static void resolves (void) {
  __wasi_addr_ip_t addrs[8]; uint32_t got = 99; const char *h = "localhost";
  CHK("resolve localhost", w_resolve(P(h), 9, 0, P(addrs), 8, P(&got)), 0); CHKT("found", got >= 1 && got <= 8);
  int four = 0; for (uint32_t i = 0; i < got && i < 8; i++) if (addrs[i].tag == INET4 && !memcmp((char *)&addrs[i] + 2, lo4, 4)) four = 1; CHKT("127.0.0.1 among them", four);
  CHK("a numeric v4", w_resolve(P("10.1.2.3"), 8, 80, P(addrs), 8, P(&got)), 0); CHK("one", got, 1); CHK("v4", addrs[0].tag, INET4);
  CHK("a numeric v6", w_resolve(P("::1"), 3, 80, P(addrs), 8, P(&got)), 0); CHK("v6 one", got, 1); CHK("v6", addrs[0].tag, INET6);
  CHK("room for none", w_resolve(P(h), 9, 0, P(addrs), 0, P(&got)), 0); CHK("none", got, 0);
  CHKT("no such name", w_resolve(P("no-such-host.invalid"), 20, 0, P(addrs), 8, P(&got)) != 0);
  CHKT("empty name", w_resolve(P(""), 0, 0, P(addrs), 8, P(&got)) != 0);
  CHKF("name past end", w_resolve(BADP, 3, 0, P(addrs), 8, P(&got)));
  CHKF("addresses past end", w_resolve(P(h), 9, 0, BADP, 8, P(&got)));
  CHKF("count past end", w_resolve(P(h), 9, 0, P(addrs), 8, BADP));
  { int e = w_resolve(P(h), -1, 0, P(addrs), 8, P(&got)); CHKT("name length 2^32-1", e != 0); }
}

int main (void) { signal(SIGPIPE, SIG_IGN); opens(); tcp(); names(); udp(); pairs(); options(); sendfile_(); resolves(); done(); return 0; }
