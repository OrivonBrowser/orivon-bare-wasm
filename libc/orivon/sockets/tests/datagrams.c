// Datagrams and streams over loopback: many messages in one call, what a packet was told about, peeking, corking and
// segmenting, and the flags programs pass.
#include <arpa/inet.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <netinet/udp.h>
#include <signal.h>
#include <sys/time.h>
#include <sys/uio.h>
#include <time.h>
#include "common.h"

static struct sockaddr_in here(int port) {
  struct sockaddr_in a = { 0 };
  a.sin_family = AF_INET;
  a.sin_port = htons(port);
  a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  return a;
}
static int udp(struct sockaddr_in *bound) {
  int fd = socket(AF_INET, SOCK_DGRAM, 0);
  struct sockaddr_in a = here(0);
  socklen_t n = sizeof a;
  bind(fd, (struct sockaddr *)&a, n);
  getsockname(fd, (struct sockaddr *)bound, &n);
  return fd;
}

static void packet(int fd) {
  char data[64] = { 0 };
  struct iovec iov = { data, sizeof data - 1 };
  union { char bytes[512]; struct cmsghdr align; } control;
  struct sockaddr_in from;
  struct msghdr m = { &from, sizeof from, &iov, 1, control.bytes, sizeof control.bytes, 0 };
  m.msg_name = &from;
  m.msg_namelen = sizeof from;
  m.msg_iov = &iov;
  m.msg_iovlen = 1;
  m.msg_control = control.bytes;
  m.msg_controllen = sizeof control.bytes;
  long got = recvmsg(fd, &m, 0);
  printf("packet %ld %s", got, data);
  int seen[5] = { 0 };
  for (struct cmsghdr *c = CMSG_FIRSTHDR(&m); c; c = CMSG_NXTHDR(&m, c)) {
    if (c->cmsg_level == SOL_SOCKET && c->cmsg_type == SCM_TIMESTAMP) {
      struct timeval tv;
      memcpy(&tv, CMSG_DATA(c), sizeof tv);
      seen[0] = tv.tv_sec > 1000000000 && tv.tv_usec >= 0 && tv.tv_usec < 1000000;
    } else if (c->cmsg_level == IPPROTO_IP && c->cmsg_type == IP_PKTINFO) {
      struct in_pktinfo info;
      memcpy(&info, CMSG_DATA(c), sizeof info);
      seen[1] = info.ipi_ifindex == 1 && info.ipi_addr.s_addr == htonl(INADDR_LOOPBACK);
    } else if (c->cmsg_level == IPPROTO_IP && c->cmsg_type == IP_TTL) {
      int ttl;
      memcpy(&ttl, CMSG_DATA(c), sizeof ttl);
      seen[2] = ttl;
    } else if (c->cmsg_level == IPPROTO_IP && c->cmsg_type == IP_TOS) seen[3] = *(unsigned char *)CMSG_DATA(c);
    else if (c->cmsg_level == IPPROTO_IP && c->cmsg_type == IP_ORIGDSTADDR) {
      struct sockaddr_in to;
      memcpy(&to, CMSG_DATA(c), sizeof to);
      seen[4] = to.sin_addr.s_addr == htonl(INADDR_LOOPBACK) && to.sin_port != 0;
    }
  }
  printf(" time %d pktinfo %d ttl %d tos %d dest %d flags %d\n", seen[0], seen[1], seen[2], seen[3], seen[4], m.msg_flags);
}

int main(void) {
  signal(SIGPIPE, SIG_IGN);
  struct sockaddr_in a, b;
  int one = 1, zero = 0;
  int rx = udp(&a), tx = udp(&b);
  RESULT(setsockopt(rx, SOL_SOCKET, SO_TIMESTAMP, &one, sizeof one));
  RESULT(setsockopt(rx, IPPROTO_IP, IP_PKTINFO, &one, sizeof one));
  RESULT(setsockopt(rx, IPPROTO_IP, IP_RECVTTL, &one, sizeof one));
  RESULT(setsockopt(rx, IPPROTO_IP, IP_RECVTOS, &one, sizeof one));
  RESULT(setsockopt(rx, IPPROTO_IP, IP_RECVORIGDSTADDR, &one, sizeof one));
  int ttl = 7, tos = 4;
  setsockopt(tx, IPPROTO_IP, IP_TTL, &ttl, sizeof ttl);
  setsockopt(tx, IPPROTO_IP, IP_TOS, &tos, sizeof tos);
  RESULT(sendto(tx, "first", 5, 0, (struct sockaddr *)&a, sizeof a));
  packet(rx);
  // A datagram's own TTL and type of service.
  union { char bytes[CMSG_SPACE(sizeof(int))]; struct cmsghdr align; } control = { { 0 } };
  struct iovec iov = { "second", 6 };
  struct msghdr m = { 0 };
  m.msg_name = &a;
  m.msg_namelen = sizeof a;
  m.msg_iov = &iov;
  m.msg_iovlen = 1;
  m.msg_control = control.bytes;
  m.msg_controllen = sizeof control.bytes;
  struct cmsghdr *c = CMSG_FIRSTHDR(&m);
  c->cmsg_level = IPPROTO_IP;
  c->cmsg_type = IP_TTL;
  c->cmsg_len = CMSG_LEN(sizeof(int));
  ttl = 3;
  memcpy(CMSG_DATA(c), &ttl, sizeof ttl);
  RESULT(sendmsg(tx, &m, 0));
  packet(rx);
  setsockopt(rx, SOL_SOCKET, SO_TIMESTAMP, &zero, sizeof zero);
  setsockopt(rx, IPPROTO_IP, IP_PKTINFO, &zero, sizeof zero);
  setsockopt(rx, IPPROTO_IP, IP_RECVTTL, &zero, sizeof zero);
  setsockopt(rx, IPPROTO_IP, IP_RECVTOS, &zero, sizeof zero);
  setsockopt(rx, IPPROTO_IP, IP_RECVORIGDSTADDR, &zero, sizeof zero);

  // sendmmsg and recvmmsg.
  struct mmsghdr out[3] = { 0 };
  struct iovec parts[3] = { { "aa", 2 }, { "bbbb", 4 }, { "c", 1 } };
  for (int i = 0; i < 3; i++) {
    out[i].msg_hdr.msg_name = &a;
    out[i].msg_hdr.msg_namelen = sizeof a;
    out[i].msg_hdr.msg_iov = &parts[i];
    out[i].msg_hdr.msg_iovlen = 1;
  }
  RESULT(sendmmsg(tx, out, 3, 0));
  printf("lengths %u %u %u\n", out[0].msg_len, out[1].msg_len, out[2].msg_len);
  struct mmsghdr in[4] = { 0 };
  char room[4][16];
  struct iovec into[4];
  struct sockaddr_in froms[4];
  for (int i = 0; i < 4; i++) {
    into[i] = (struct iovec){ room[i], sizeof room[i] };
    in[i].msg_hdr.msg_name = &froms[i];
    in[i].msg_hdr.msg_namelen = sizeof froms[i];
    in[i].msg_hdr.msg_iov = &into[i];
    in[i].msg_hdr.msg_iovlen = 1;
  }
  RESULT(recvmmsg(rx, in, 4, MSG_WAITFORONE, 0));
  printf("got %u %u %u from the sender %d\n", in[0].msg_len, in[1].msg_len, in[2].msg_len, froms[0].sin_port == b.sin_port);
  struct timespec limit = { 0, 1 };
  sendto(tx, "t", 1, 0, (struct sockaddr *)&a, sizeof a);
  sendto(tx, "u", 1, 0, (struct sockaddr *)&a, sizeof a);
  RESULT(recvmmsg(rx, in, 4, 0, &limit));
  RESULT(recvmmsg(rx, in, 4, MSG_DONTWAIT, 0));
  RESULT(recv(rx, room[0], 4, MSG_DONTWAIT));
  RESULT(recv(rx, room[0], 4, MSG_ERRQUEUE));
  // Truncation and peeking.
  char small[4];
  sendto(tx, "0123456789", 10, 0, (struct sockaddr *)&a, sizeof a);
  RESULT(recv(rx, small, 4, MSG_PEEK | MSG_TRUNC));
  RESULT(recv(rx, small, 4, MSG_PEEK));
  struct iovec s = { small, 4 };
  struct msghdr t = { 0 };
  t.msg_iov = &s;
  t.msg_iovlen = 1;
  long got = recvmsg(rx, &t, 0);
  printf("truncated %ld flag %d\n", got, !!(t.msg_flags & MSG_TRUNC));
  // Corked and segmented.
  RESULT(setsockopt(tx, IPPROTO_UDP, UDP_CORK, &one, sizeof one));
  connect(tx, (struct sockaddr *)&a, sizeof a);
  send(tx, "co", 2, 0);
  send(tx, "rk", 2, 0);
  RESULT(recv(rx, room[0], 16, MSG_DONTWAIT));
  RESULT(setsockopt(tx, IPPROTO_UDP, UDP_CORK, &zero, sizeof zero));
  RESULT(recv(rx, room[0], 16, 0));
  send(tx, "mo", 2, MSG_MORE);
  send(tx, "re", 2, 0);
  RESULT(recv(rx, room[0], 16, 0));
  int segment = 3;
  RESULT(setsockopt(tx, IPPROTO_UDP, UDP_SEGMENT, &segment, sizeof segment));
  RESULT(send(tx, "abcdefgh", 8, 0));
  RESULT(recv(rx, room[0], 16, 0));
  RESULT(recv(rx, room[0], 16, 0));
  RESULT(recv(rx, room[0], 16, 0));

  // TCP over loopback.
  int server = socket(AF_INET, SOCK_STREAM, 0);
  struct sockaddr_in listening = here(0);
  socklen_t n = sizeof listening;
  setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
  bind(server, (struct sockaddr *)&listening, n);
  getsockname(server, (struct sockaddr *)&listening, &n);
  listen(server, 4);
  struct tcp_info info;
  socklen_t size = sizeof info;
  getsockopt(server, IPPROTO_TCP, TCP_INFO, &info, &size);
  printf("listening state %d\n", info.tcpi_state);
  int client = socket(AF_INET, SOCK_STREAM, 0);
  RESULT(connect(client, (struct sockaddr *)&listening, sizeof listening));
  int conn = accept(server, 0, 0);
  size = sizeof info;
  getsockopt(client, IPPROTO_TCP, TCP_INFO, &info, &size);
  printf("established %d rtt %d\n", info.tcpi_state, info.tcpi_rtt > 0);
  int low = 6;
  RESULT(setsockopt(conn, SOL_SOCKET, SO_RCVLOWAT, &low, sizeof low));
  send(client, "abc", 3, 0);
  struct timeval wait = { 0, 200000 };
  setsockopt(conn, SOL_SOCKET, SO_RCVTIMEO, &wait, sizeof wait);
  char text[32] = { 0 };
  RESULT(recv(conn, text, sizeof text, MSG_DONTWAIT));
  send(client, "defgh", 5, 0);
  usleep(100000);
  RESULT(recv(conn, text, sizeof text, 0));
  int off = 2;
  RESULT(setsockopt(conn, SOL_SOCKET, SO_PEEK_OFF, &off, sizeof off));
  send(client, "01234567", 8, 0);
  usleep(100000);
  memset(text, 0, sizeof text);
  RESULT(recv(conn, text, 3, MSG_PEEK));
  printf("peeked %s\n", text);
  RESULT(recv(conn, text, 3, MSG_PEEK));
  printf("peeked %s\n", text);
  RESULT(recv(conn, text, 4, 0));
  printf("read %.4s\n", text);
  RESULT(send(conn, "m", 1, MSG_MORE | MSG_NOSIGNAL));
  RESULT(recv(client, text, 1, MSG_WAITALL));
  RESULT(shutdown(conn, SHUT_WR));
  RESULT(recv(client, text, 1, 0));
  RESULT(send(conn, "x", 1, MSG_NOSIGNAL));
  close(conn);
  usleep(100000);
  send(client, "y", 1, 0);
  usleep(100000);
  errno = 0;
  long late = send(client, "z", 1, MSG_NOSIGNAL);
  printf("after the peer left: %s\n", late < 0 ? (errno == EPIPE || errno == ECONNRESET ? "broken" : err()) : "ok");
  return 0;
}
