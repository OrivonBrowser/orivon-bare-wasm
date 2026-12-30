// covers: o:EPOLLIN o:EPOLLOUT o:EPOLLERR o:EPOLLHUP o:EPOLLET o:EPOLLONESHOT o:EPOLLRDHUP o:EPOLLPRI
// covers: o:EPOLLRDNORM o:EPOLLRDBAND o:EPOLLWRNORM o:EPOLLWRBAND o:EPOLLMSG o:EPOLLWAKEUP o:EPOLLEXCLUSIVE
#include "common.h"
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <signal.h>

#define ALL (EPOLLIN | EPOLLOUT | EPOLLRDHUP | EPOLLPRI | EPOLLRDNORM | EPOLLRDBAND | EPOLLWRNORM | EPOLLMSG)
static void look(const char *n, int fd, uint32_t want) {
  int ep = epoll_create1(0); struct epoll_event e = {want, {.fd = fd}}, o;
  if (epoll_ctl(ep, EPOLL_CTL_ADD, fd, &e) != 0) { printf("%s: add %s\n", n, en(errno)); close(ep); return; }
  int r = epoll_wait(ep, &o, 1, 100);
  printf("%s: %d 0x%x\n", n, r, r == 1 ? o.events : 0);
  close(ep);
}
static void both(const char *n, int fd) { char b[80]; look(n, fd, ALL); snprintf(b, sizeof b, "%s, nothing asked", n); look(b, fd, 0); }

static int tcp_pair(int *c, int *s) {
  int l = socket(AF_INET, SOCK_STREAM, 0); struct sockaddr_in a = {.sin_family = AF_INET}; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); socklen_t n = sizeof a;
  if (bind(l, (void *)&a, n) || listen(l, 4) || getsockname(l, (void *)&a, &n)) return -1;
  *c = socket(AF_INET, SOCK_STREAM, 0); if (connect(*c, (void *)&a, n)) return -1;
  *s = accept(l, 0, 0); close(l); return 0;
}
int main(void) {
  signal(SIGPIPE, SIG_IGN);
  int p[2]; pipe(p);
  both("pipe read empty", p[0]);
  both("pipe write empty", p[1]);
  write(p[1], "abc", 3);
  both("pipe read data", p[0]);
  close(p[1]);
  both("pipe data, writer gone", p[0]);
  char buf[65536]; read(p[0], buf, 16);
  both("pipe empty, writer gone", p[0]);
  close(p[0]);
  pipe(p); close(p[0]);
  both("pipe reader gone", p[1]);
  close(p[1]);
  pipe(p); fcntl(p[1], F_SETFL, O_NONBLOCK); memset(buf, 1, sizeof buf); while (write(p[1], buf, 4096) > 0) {}
  both("pipe full", p[1]);
  close(p[0]);
  look("pipe full, reader gone, error", p[1], 0);
  close(p[1]);

  // each name asked alone
  pipe(p); write(p[1], "x", 1);
  look("only RDNORM", p[0], EPOLLRDNORM);
  look("only WRNORM", p[1], EPOLLWRNORM);
  look("only IN", p[0], EPOLLIN);
  look("only OUT", p[1], EPOLLOUT);
  look("RDNORM and IN", p[0], EPOLLIN | EPOLLRDNORM);
  look("only RDBAND", p[0], EPOLLRDBAND);
  look("only MSG", p[0], EPOLLMSG);
  close(p[0]); close(p[1]);

  int u[2]; socketpair(AF_UNIX, SOCK_STREAM, 0, u);
  both("unix idle", u[0]);
  write(u[1], "q", 1);
  both("unix data", u[0]);
  read(u[0], buf, 1);
  shutdown(u[1], SHUT_WR);
  both("unix peer shut write", u[0]);
  R("unix eof read", read(u[0], buf, 4));
  shutdown(u[0], SHUT_WR);
  both("unix both shut", u[0]);
  close(u[0]); close(u[1]);
  socketpair(AF_UNIX, SOCK_STREAM, 0, u);
  close(u[1]);
  both("unix peer closed", u[0]);
  close(u[0]);
  socketpair(AF_UNIX, SOCK_DGRAM, 0, u);
  both("unix dgram idle", u[0]);
  send(u[1], "", 0, 0);
  both("unix dgram empty message", u[0]);
  close(u[0]); close(u[1]);

  int c, s;
  if (tcp_pair(&c, &s)) { printf("tcp pair %s\n", en(errno)); return 1; }
  both("tcp idle", c);
  send(s, "hi", 2, 0); usleep(100000);
  both("tcp data", c);
  read(c, buf, 2);
  shutdown(s, SHUT_WR); usleep(100000);
  both("tcp peer shut write", c);
  shutdown(c, SHUT_WR); usleep(100000);
  both("tcp both shut", c);
  close(c); close(s);
  tcp_pair(&c, &s);
  struct linger lg = {1, 0}; setsockopt(s, SOL_SOCKET, SO_LINGER, &lg, sizeof lg); close(s); usleep(100000);
  both("tcp reset", c);
  R("tcp read after reset", read(c, buf, 4));
  close(c);
  int fresh = socket(AF_INET, SOCK_STREAM, 0);
  listen(fresh, 4);
  both("tcp listening", fresh);
  struct sockaddr_in a; socklen_t n = sizeof a; getsockname(fresh, (void *)&a, &n); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  int c2 = socket(AF_INET, SOCK_STREAM, 0); connect(c2, (void *)&a, n); usleep(100000);
  both("tcp listening with one", fresh);
  close(fresh); close(c2);
  // refused
  int l = socket(AF_INET, SOCK_STREAM, 0); struct sockaddr_in z = {.sin_family = AF_INET}; z.sin_addr.s_addr = htonl(INADDR_LOOPBACK); bind(l, (void *)&z, sizeof z); n = sizeof z; getsockname(l, (void *)&z, &n); close(l);
  int k = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
  R("connect refused port", connect(k, (void *)&z, sizeof z));
  usleep(200000);
  look("tcp refused", k, EPOLLIN | EPOLLOUT);
  int se = -1; socklen_t sl = sizeof se; getsockopt(k, SOL_SOCKET, SO_ERROR, &se, &sl); printf("SO_ERROR %s\n", en(se));
  close(k);
  int us = socket(AF_INET, SOCK_DGRAM, 0);
  both("udp idle", us);
  close(us);

  int ev = eventfd(0, 0);
  look("eventfd 0", ev, EPOLLIN | EPOLLOUT);
  eventfd_write(ev, 5);
  look("eventfd 5", ev, EPOLLIN | EPOLLOUT);
  eventfd_read(ev, &(eventfd_t){0});
  eventfd_write(ev, 0xfffffffffffffffeULL);
  look("eventfd max", ev, EPOLLIN | EPOLLOUT);
  close(ev);

  // edge: room in a full pipe is told once
  pipe(p); fcntl(p[1], F_SETFL, O_NONBLOCK); while (write(p[1], buf, 4096) > 0) {}
  int ep = epoll_create1(0); struct epoll_event e = {EPOLLOUT | EPOLLET, {0}}, o;
  epoll_ctl(ep, EPOLL_CTL_ADD, p[1], &e);
  R("edge full", epoll_wait(ep, &o, 1, 20));
  read(p[0], buf, 65536);
  R("edge room", epoll_wait(ep, &o, 1, 100));
  R("edge room again", epoll_wait(ep, &o, 1, 20));
  close(p[0]);
  R("edge reader gone", epoll_wait(ep, &o, 1, 100)); printf("events 0x%x\n", o.events);
  close(p[1]); close(ep);

  // EXCLUSIVE: its rules
  pipe(p); ep = epoll_create1(0);
  e.events = EPOLLIN | EPOLLEXCLUSIVE; R("exclusive add", epoll_ctl(ep, EPOLL_CTL_ADD, p[0], &e));
  R("exclusive mod", epoll_ctl(ep, EPOLL_CTL_MOD, p[0], &e));
  epoll_ctl(ep, EPOLL_CTL_DEL, p[0], 0);
  e.events = EPOLLIN | EPOLLEXCLUSIVE | EPOLLONESHOT; R("exclusive with oneshot", epoll_ctl(ep, EPOLL_CTL_ADD, p[0], &e));
  e.events = EPOLLIN | EPOLLEXCLUSIVE | EPOLLRDHUP; R("exclusive with rdhup", epoll_ctl(ep, EPOLL_CTL_ADD, p[0], &e));
  e.events = EPOLLIN; epoll_ctl(ep, EPOLL_CTL_ADD, p[0], &e);
  e.events = EPOLLIN | EPOLLEXCLUSIVE; R("mod to exclusive", epoll_ctl(ep, EPOLL_CTL_MOD, p[0], &e));
  epoll_ctl(ep, EPOLL_CTL_DEL, p[0], 0);
  e.events = EPOLLIN | EPOLLWAKEUP; R("wakeup add", epoll_ctl(ep, EPOLL_CTL_ADD, p[0], &e));
  write(p[1], "1", 1); R("wakeup reports", epoll_wait(ep, &o, 1, 100)); printf("events 0x%x\n", o.events);
  // oneshot: even an error waits for the rearm
  e.events = EPOLLIN | EPOLLONESHOT; epoll_ctl(ep, EPOLL_CTL_MOD, p[0], &e);
  R("oneshot fires", epoll_wait(ep, &o, 1, 100));
  close(p[1]);
  R("oneshot silent on hangup", epoll_wait(ep, &o, 1, 20));
  R("oneshot rearm", epoll_ctl(ep, EPOLL_CTL_MOD, p[0], &e));
  R("then fires", epoll_wait(ep, &o, 1, 100)); printf("events 0x%x\n", o.events);
  return 0;
}
