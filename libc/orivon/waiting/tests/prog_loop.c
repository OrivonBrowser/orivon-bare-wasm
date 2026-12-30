// build: fork
// covers: f:epoll_create1 f:epoll_ctl f:epoll_wait o:EPOLLIN o:EPOLLOUT o:EPOLLRDHUP o:EPOLLET o:FIONBIO
// The event loop of a small server (as redis's and libevent's): a listening socket, clients read and written without blocking,
// EPOLLOUT asked only while an answer does not fit, a timerfd tick, and SIGTERM through a signalfd.
#include "common.h"
#include <sys/epoll.h>
#include <sys/socket.h>
#include <sys/signalfd.h>
#include <sys/timerfd.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <signal.h>

#define CLIENTS 40
#define SIZE 300000
struct conn { char *buf; int have, sent, eof; };
static struct conn conns[1024];

static int client(struct sockaddr_in *a, int n) {
  int c = socket(AF_INET, SOCK_STREAM, 0); if (connect(c, (void *)a, sizeof *a)) return 1;
  static char out[SIZE], in[SIZE];
  for (int i = 0; i < SIZE; i++) out[i] = (char)(i * 7 + n);
  for (int at = 0; at < SIZE;) { int w = write(c, out + at, SIZE - at); if (w <= 0) return 2; at += w; }
  shutdown(c, SHUT_WR);
  int got = 0; for (;;) { int r = read(c, in + got, SIZE - got); if (r <= 0) break; got += r; }
  return got == SIZE && !memcmp(in, out, SIZE) ? 0 : 3;
}
int main(void) {
  signal(SIGPIPE, SIG_IGN);
  int l = socket(AF_INET, SOCK_STREAM, 0); struct sockaddr_in a = {.sin_family = AF_INET}; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); socklen_t len = sizeof a;
  bind(l, (void *)&a, len); listen(l, 128); getsockname(l, (void *)&a, &len);
  int on = 1; ioctl(l, FIONBIO, &on);
  fflush(stdout);
  pid_t kids = fork();
  if (kids == 0) { // one process that starts every client and waits for them
    close(l);
    for (int i = 0; i < CLIENTS; i++) if (fork() == 0) _exit(client(&a, i));
    int bad = 0, st; for (int i = 0; i < CLIENTS; i++) { wait(&st); if (!WIFEXITED(st) || WEXITSTATUS(st)) bad++; }
    printf("clients bad %d\n", bad); fflush(stdout); kill(getppid(), SIGTERM); _exit(0);
  }
  sigset_t s; sigemptyset(&s); sigaddset(&s, SIGTERM); sigprocmask(SIG_BLOCK, &s, 0);
  int sig = signalfd(-1, &s, SFD_NONBLOCK), tick = timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK), ep = epoll_create1(EPOLL_CLOEXEC);
  struct itimerspec it = {{0, 50000000}, {0, 50000000}}; timerfd_settime(tick, 0, &it, 0);
  struct epoll_event e = {EPOLLIN, {.fd = l}}; epoll_ctl(ep, EPOLL_CTL_ADD, l, &e);
  e.data.fd = sig; epoll_ctl(ep, EPOLL_CTL_ADD, sig, &e); e.data.fd = tick; epoll_ctl(ep, EPOLL_CTL_ADD, tick, &e);
  int running = 1, accepted = 0, closed = 0, ticks = 0, errors = 0;
  while (running) {
    struct epoll_event ev[16]; int n = epoll_wait(ep, ev, 16, 10000);
    if (n == 0) { printf("stalled: accepted %d closed %d\n", accepted, closed); break; }
    for (int i = 0; i < n; i++) {
      int fd = ev[i].data.fd;
      if (fd == l) { int c; while ((c = accept(l, 0, 0)) >= 0) { ioctl(c, FIONBIO, &on); conns[c] = (struct conn){malloc(SIZE), 0, 0, 0}; e.events = EPOLLIN | EPOLLRDHUP; e.data.fd = c; epoll_ctl(ep, EPOLL_CTL_ADD, c, &e); accepted++; } if (errno != EAGAIN) errors++; }
      else if (fd == sig) running = 0;
      else if (fd == tick) { unsigned long long v; if (read(tick, &v, 8) == 8) ticks++; }
      else {
        struct conn *c = &conns[fd];
        if (ev[i].events & EPOLLIN) { int r = read(fd, c->buf + c->have, SIZE - c->have); if (r > 0) c->have += r; else if (r == 0) c->eof = 1; else if (errno != EAGAIN) errors++; }
        if (c->sent < c->have) { int w = write(fd, c->buf + c->sent, c->have - c->sent); if (w > 0) c->sent += w; else if (errno != EAGAIN) errors++; }
        if (c->eof && c->sent == c->have) { epoll_ctl(ep, EPOLL_CTL_DEL, fd, 0); close(fd); free(c->buf); closed++; continue; }
        e.events = (c->eof ? 0 : EPOLLIN | EPOLLRDHUP) | (c->sent < c->have ? EPOLLOUT : 0); e.data.fd = fd; epoll_ctl(ep, EPOLL_CTL_MOD, fd, &e);
      }
    }
  }
  waitpid(kids, 0, 0);
  printf("accepted %d closed %d errors %d\n", accepted, closed, errors);
  return 0;
}
