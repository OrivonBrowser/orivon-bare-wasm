// covers: f:socket f:bind f:sendto f:recvfrom f:recv f:send f:connect f:recvmmsg f:sendmmsg f:getpeername f:getsockname o:UDP_SEGMENT o:UDP_CORK o:SO_BROADCAST o:SO_TIMESTAMP o:SO_TIMESTAMPNS o:SO_DOMAIN o:SO_TYPE o:SO_PROTOCOL b:31 b:32 w:sock_recv_from w:sock_send_to w:sock_bind w:sock_status
#include "t.h"
#include <netinet/udp.h>

static unsigned char big[70000], back[70000];
static void one(const char *label, int to, int from, size_t len) {
  for (size_t i = 0; i < len && i < sizeof big; i++) big[i] = i * 31 + len;
  errno = 0;
  ssize_t w = send(to, big, len, 0);
  if (w < 0) { printf("%s: %s\n", label, en(errno)); return; }
  struct pollfd p = {from, POLLIN, 0};
  if (poll(&p, 1, 2000) != 1) { printf("%s: sent, nothing came\n", label); return; }
  ssize_t n = recv(from, back, sizeof back, 0);
  printf("%s: sent %zd got %zd same %d\n", label, w, n, n >= 0 && !memcmp(big, back, n));
}

int main(void) {
  int pa, pb, a = udp_bound(&pa), b = udp_bound(&pb);
  struct sockaddr_in to = lo4(pb), from, me = lo4(pa);
  socklen_t n;
  char buf[64] = {0};

  R("SO_TYPE", geti(a, SOL_SOCKET, SO_TYPE) == SOCK_DGRAM);
  R("SO_DOMAIN", geti(a, SOL_SOCKET, SO_DOMAIN) == AF_INET);
  R("SO_PROTOCOL", geti(a, SOL_SOCKET, SO_PROTOCOL));
  R("send unconnected", send(a, "x", 1, 0));
  R("getpeername unconnected", getpeername(a, SA(&from), (n = sizeof from, &n)));
  R("sendto", sendto(a, "ping", 4, 0, SA(&to), sizeof to));
  n = sizeof from;
  R("recvfrom", recvfrom(b, buf, sizeof buf, 0, SA(&from), &n));
  printf("from a's port %d len %d loopback %d '%s'\n", ntohs(from.sin_port) == pa, (int)n, from.sin_addr.s_addr == htonl(INADDR_LOOPBACK), buf);
  R("empty datagram", sendto(a, buf, 0, 0, SA(&to), sizeof to));
  ev("empty is readable", b, POLLIN, 2000);
  n = sizeof from;
  R("recvfrom empty", recvfrom(b, buf, sizeof buf, 0, SA(&from), &n));
  ev("then quiet", b, POLLIN, 0);
  sendto(a, "abcdef", 6, 0, SA(&to), sizeof to);
  msleep(30);
  memset(buf, 0, sizeof buf);
  R("cut short", recv(b, buf, 3, 0));
  printf("'%s'\n", buf);
  R("rest is gone", recv(b, buf, 3, MSG_DONTWAIT));
  sendto(a, "abcdef", 6, 0, SA(&to), sizeof to);
  msleep(30);
  R("peek with trunc", recv(b, buf, 2, MSG_PEEK | MSG_TRUNC));
  R("trunc says the size", recv(b, buf, 2, MSG_TRUNC));
  R("zero buffer takes it", (sendto(a, "zz", 2, 0, SA(&to), sizeof to), msleep(30), recv(b, buf, 0, 0)));
  R("gone", recv(b, buf, 4, MSG_DONTWAIT));
  R("send 4 no address", sendto(a, "x", 1, 0, 0, 0));
  R("short address", sendto(a, "x", 1, 0, SA(&to), 4));
  struct sockaddr_in zero = lo4(0);
  R("to port 0", sendto(a, "x", 1, 0, SA(&zero), sizeof zero));

  /* connected */
  R("connect", connect(a, SA(&to), sizeof to));
  R("connect b", connect(b, SA(&me), sizeof me));
  n = sizeof from;
  R("getpeername", getpeername(a, SA(&from), &n));
  printf("peer is b %d\n", ntohs(from.sin_port) == pb);
  size_t sizes[] = {1, 1472, 1473, 9000, 60000, 65507, 65508, 70000};
  for (unsigned i = 0; i < sizeof sizes / sizeof *sizes; i++) {
    char label[32];
    snprintf(label, sizeof label, "size %zu", sizes[i]);
    one(label, a, b, sizes[i]);
  }
  /* a third sender is not heard by a connected socket */
  int pc, c = udp_bound(&pc);
  struct sockaddr_in tob = lo4(pb);
  sendto(c, "intruder", 8, 0, SA(&tob), sizeof tob);
  msleep(100);
  R("filtered", recv(b, buf, sizeof buf, MSG_DONTWAIT));
  send(a, "friend", 6, 0);
  msleep(30);
  R("friend heard", recv(b, buf, sizeof buf, MSG_DONTWAIT));
  struct sockaddr unspec = {0};
  unspec.sa_family = AF_UNSPEC;
  R("disconnect", connect(b, &unspec, sizeof unspec));
  R("getpeername now", getpeername(b, SA(&from), (n = sizeof from, &n)));
  sendto(c, "welcome", 7, 0, SA(&tob), sizeof tob);
  msleep(30);
  /* a port bound by number stays bound after the disconnect, and hears any sender again */
  int pf, f = udp_bound(&pf);
  close(f);
  struct sockaddr_in tof = lo4(pf);
  f = socket(AF_INET, SOCK_DGRAM, 0);
  R("bind a named port", bind(f, SA(&tof), sizeof tof));
  R("connect it", connect(f, SA(&me), sizeof me));
  R("disconnect it", connect(f, &unspec, sizeof unspec));
  sendto(c, "welcome", 7, 0, SA(&tof), sizeof tof);
  msleep(30);
  R("any sender again", recv(f, buf, sizeof buf, MSG_DONTWAIT));
  close(f);
  /* b gave its port up with the disconnect: bind a new socket where it was */
  close(b);
  b = socket(AF_INET, SOCK_DGRAM, 0);
  R("bind it again", bind(b, SA(&tob), sizeof tob));
  int w6 = socket(AF_INET, SOCK_DGRAM, 0);
  struct sockaddr_in6 v6 = {0};
  v6.sin6_family = AF_INET6;
  R("udp bind wrong family", bind(w6, SA(&v6), sizeof v6));
  close(w6);

  /* a port nobody has: the connected sender is told */
  int dead_port, dead = udp_bound(&dead_port);
  close(dead);
  struct sockaddr_in gone = lo4(dead_port);
  int d = socket(AF_INET, SOCK_DGRAM, 0);
  connect(d, SA(&gone), sizeof gone);
  R("send into the void", send(d, "x", 1, 0));
  msleep(150);
  close(d);
  d = socket(AF_INET, SOCK_DGRAM, 0);
  R("unconnected into the void", sendto(d, "x", 1, 0, SA(&gone), sizeof gone));
  msleep(100);
  R("is not told", recv(d, buf, 1, MSG_DONTWAIT));
  close(d);

  /* bursts: all sent; most arrive on a machine at rest, at least the first hundred */
  int big_buf = 4 << 20;
  setsockopt(b, SOL_SOCKET, SO_RCVBUF, &big_buf, sizeof big_buf);
  int sent = 0, got = 0;
  for (int i = 0; i < 10000; i++) sent += send(a, "0123456789", 10, 0) == 10;
  while (recv(b, buf, sizeof buf, MSG_DONTWAIT) == 10 || (msleep(100), recv(b, buf, sizeof buf, MSG_DONTWAIT) == 10)) got++;
  printf("burst: sent %d, at least 100 arrived %d, no more than sent %d\n", sent, got >= 100, got <= 10000);
  /* 2000 in order, one at a time, none lost */
  int lost = 0;
  for (int i = 0; i < 2000; i++) {
    int v = i, w = -1;
    send(a, &v, sizeof v, 0);
    if (recv(b, &w, sizeof w, 0) != sizeof w || w != i) lost++;
  }
  printf("2000 round trips: %d wrong\n", lost);

  /* many at once */
  struct mmsghdr m[5];
  struct iovec iv[5][2];
  char out[5][8], in[5][8];
  memset(m, 0, sizeof m);
  for (int i = 0; i < 5; i++) {
    snprintf(out[i], 8, "msg%d", i);
    iv[i][0] = (struct iovec){out[i], 2};
    iv[i][1] = (struct iovec){out[i] + 2, 2 + i % 2};
    m[i].msg_hdr.msg_iov = iv[i];
    m[i].msg_hdr.msg_iovlen = 2;
  }
  R("sendmmsg", sendmmsg(a, m, 5, 0));
  printf("lengths %u %u %u %u %u\n", m[0].msg_len, m[1].msg_len, m[2].msg_len, m[3].msg_len, m[4].msg_len);
  msleep(100);
  memset(m, 0, sizeof m);
  memset(in, 0, sizeof in);
  for (int i = 0; i < 5; i++) {
    iv[i][0] = (struct iovec){in[i], 8};
    m[i].msg_hdr.msg_iov = iv[i];
    m[i].msg_hdr.msg_iovlen = 1;
  }
  R("recvmmsg some", recvmmsg(b, m, 3, 0, 0));
  printf("%s %s %s %u %u %u\n", in[0], in[1], in[2], m[0].msg_len, m[1].msg_len, m[2].msg_len);
  R("recvmmsg waitforone", recvmmsg(b, m, 5, MSG_WAITFORONE, 0));
  printf("%s %s\n", in[0], in[1]);
  R("recvmmsg empty", recvmmsg(b, m, 5, MSG_DONTWAIT, 0));
  send(a, "x", 1, 0);
  msleep(30);
  struct timespec to_ = {0, 100000000};
  R("recvmmsg with a time limit", recvmmsg(b, m, 1, 0, &to_));
  R("sendmmsg of none", sendmmsg(a, m, 0, 0));

  /* cork and segment */
  R("cork", setsockopt(a, IPPROTO_UDP, UDP_CORK, &(int){1}, 4));
  R("cork reads", geti(a, IPPROTO_UDP, UDP_CORK));
  send(a, "one", 3, 0);
  send(a, "two", 3, 0);
  msleep(50);
  R("held", recv(b, buf, sizeof buf, MSG_DONTWAIT));
  R("uncork", setsockopt(a, IPPROTO_UDP, UDP_CORK, &(int){0}, 4));
  msleep(50);
  memset(buf, 0, sizeof buf);
  R("one datagram", recv(b, buf, sizeof buf, MSG_DONTWAIT));
  printf("'%s'\n", buf);
  send(a, "three", 5, MSG_MORE);
  msleep(30);
  R("MSG_MORE holds", recv(b, buf, sizeof buf, MSG_DONTWAIT));
  send(a, "four", 4, 0);
  msleep(30);
  R("then one", recv(b, buf, sizeof buf, MSG_DONTWAIT));
  R("segment", setsockopt(a, IPPROTO_UDP, UDP_SEGMENT, &(int){4}, 4));
  R("segment reads", geti(a, IPPROTO_UDP, UDP_SEGMENT));
  R("send 10", send(a, "aaaabbbbcc", 10, 0));
  msleep(50);
  for (int i = 0; i < 4; i++) { memset(buf, 0, sizeof buf); R("piece", recv(b, buf, sizeof buf, MSG_DONTWAIT)); if (buf[0]) printf("'%s'\n", buf); }
  setsockopt(a, IPPROTO_UDP, UDP_SEGMENT, &(int){0}, 4);
  R("send 10 whole", send(a, "aaaabbbbcc", 10, 0));
  msleep(30);
  R("one of 10", recv(b, buf, sizeof buf, MSG_DONTWAIT));
  R("bad segment", setsockopt(a, IPPROTO_UDP, UDP_SEGMENT, &(int){70000}, 4));

  /* broadcast */
  struct sockaddr_in all = lo4(pb);
  all.sin_addr.s_addr = htonl(INADDR_BROADCAST);
  int e = socket(AF_INET, SOCK_DGRAM, 0);
  R("broadcast default", geti(e, SOL_SOCKET, SO_BROADCAST));
  R("broadcast without it", sendto(e, "x", 1, 0, SA(&all), sizeof all));
  R("set", setsockopt(e, SOL_SOCKET, SO_BROADCAST, &(int){1}, 4));
  R("broadcast", geti(e, SOL_SOCKET, SO_BROADCAST));
  close(e);

  /* time of arrival */
  R("timestamp", setsockopt(b, SOL_SOCKET, SO_TIMESTAMP, &(int){1}, 4));
  R("timestamp reads", geti(b, SOL_SOCKET, SO_TIMESTAMP));
  for (int pass = 0; pass < 2; pass++) {
    time_t before = time(0);
    send(a, "t", 1, 0);
    char ctl[128];
    struct iovec v = {buf, sizeof buf};
    struct msghdr h = {0};
    h.msg_iov = &v; h.msg_iovlen = 1; h.msg_control = ctl; h.msg_controllen = sizeof ctl;
    R("recvmsg", recvmsg(b, &h, 0));
    for (struct cmsghdr *cm = CMSG_FIRSTHDR(&h); cm; cm = CMSG_NXTHDR(&h, cm)) {
      long sec = 0;
      if (cm->cmsg_level == SOL_SOCKET && cm->cmsg_type == SCM_TIMESTAMP) { struct timeval t; memcpy(&t, CMSG_DATA(cm), sizeof t); sec = t.tv_sec; printf("got SCM_TIMESTAMP %d\n", cm->cmsg_len == CMSG_LEN(sizeof t)); }
      else if (cm->cmsg_level == SOL_SOCKET && cm->cmsg_type == SCM_TIMESTAMPNS) { struct timespec t; memcpy(&t, CMSG_DATA(cm), sizeof t); sec = t.tv_sec; printf("got SCM_TIMESTAMPNS %d\n", cm->cmsg_len == CMSG_LEN(sizeof t)); }
      else printf("got level %d type %d\n", cm->cmsg_level, cm->cmsg_type);
      printf("close to now %d\n", sec >= before - 2 && sec <= before + 5);
    }
    if (!pass) { R("timestampns", setsockopt(b, SOL_SOCKET, SO_TIMESTAMPNS, &(int){1}, 4)); R("timestamp now", geti(b, SOL_SOCKET, SO_TIMESTAMP)); R("timestampns reads", geti(b, SOL_SOCKET, SO_TIMESTAMPNS)); }
  }
  return 0;
}
