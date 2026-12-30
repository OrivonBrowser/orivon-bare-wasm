// covers: f:accept f:socketpair f:bind f:listen f:connect f:recv f:send f:sendmsg f:recvmsg o:SO_REUSEADDR o:SO_ERROR
// build: fork
// The shapes of three server programs: an event loop with nonblocking sockets, as a key-value server has; a child that execs for
// each connection, with the socket as its input and output, as a super server does; and a master that hands a connection to a
// worker it started by exec, over a Unix socket.
#include "t.h"
#include <sys/epoll.h>
#include <sys/wait.h>

static void cloexec_off(int fd) { fcntl(fd, F_SETFD, 0); }

static int worker(int channel) {
  char ctl[CMSG_SPACE(sizeof(int))], b[8] = {0};
  struct iovec v = {b, sizeof b};
  struct msghdr h = {0};
  h.msg_iov = &v; h.msg_iovlen = 1; h.msg_control = ctl; h.msg_controllen = sizeof ctl;
  if (recvmsg(channel, &h, 0) <= 0) return 2;
  struct cmsghdr *c = CMSG_FIRSTHDR(&h);
  if (!c || c->cmsg_type != SCM_RIGHTS) return 3;
  int fd;
  memcpy(&fd, CMSG_DATA(c), sizeof fd);
  char req[64] = {0};
  if (recv(fd, req, sizeof req - 1, 0) <= 0) return 4;
  char out[96];
  int n = snprintf(out, sizeof out, "worker served '%s'", req);
  if (send(fd, out, n, 0) != n) return 5;
  close(fd);
  return 0;
}

static void event_loop(void) {
  int port, l = listener(&port, 64);
  fcntl(l, F_SETFL, O_NONBLOCK);
  int ep = epoll_create1(EPOLL_CLOEXEC);
  struct epoll_event e = {EPOLLIN, {.fd = l}}, got[32];
  epoll_ctl(ep, EPOLL_CTL_ADD, l, &e);
  enum { N = 40 };
  int cl[N], done[N] = {0};
  struct sockaddr_in a = lo4(port);
  for (int i = 0; i < N; i++) {
    cl[i] = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
    connect(cl[i], SA(&a), sizeof a);
    e.events = EPOLLOUT; e.data.fd = cl[i] | 0x10000;
    epoll_ctl(ep, EPOLL_CTL_ADD, cl[i], &e);
  }
  int accepted = 0, served = 0, answered = 0, closed = 0;
  for (long end = now_ms() + 20000; (answered < N || closed < N) && now_ms() < end;) {
    int n = epoll_wait(ep, got, 32, 500);
    for (int i = 0; i < n; i++) {
      int fd = got[i].data.fd & 0xffff, client = got[i].data.fd & 0x10000;
      if (fd == l && !client) {
        int x;
        while ((x = accept4(l, 0, 0, SOCK_NONBLOCK)) >= 0) { e.events = EPOLLIN; e.data.fd = x; epoll_ctl(ep, EPOLL_CTL_ADD, x, &e); accepted++; }
      } else if (client && (got[i].events & EPOLLOUT)) {
        if (geti(fd, SOL_SOCKET, SO_ERROR) || send(fd, "PING\r\n", 6, MSG_NOSIGNAL) != 6) continue;
        e.events = EPOLLIN; e.data.fd = fd | 0x10000;
        epoll_ctl(ep, EPOLL_CTL_MOD, fd, &e);
      } else {
        char b[64];
        ssize_t r = recv(fd, b, sizeof b, 0);
        if (client) {
          if (r == 7 && !memcmp(b, "+PONG\r\n", 7)) { answered++; close(fd); }
        } else if (r > 0) { send(fd, "+PONG\r\n", 7, MSG_NOSIGNAL); served++; }
        else if (r == 0) { closed++; close(fd); }
      }
    }
  }
  printf("event loop: accepted %d served %d answered %d closed %d\n", accepted, served, answered, closed);
  close(ep); close(l);
}

int main(int argc, char **argv) {
  setvbuf(stdout, 0, _IOLBF, 0);
  signal(SIGPIPE, SIG_IGN);
  if (argc > 1 && !strcmp(argv[1], "cat")) {
    char b[64];
    ssize_t n;
    while ((n = read(0, b, sizeof b)) > 0) write(1, b, n);
    return n < 0;
  }
  if (argc > 2 && !strcmp(argv[1], "worker")) return worker(atoi(argv[2]));
  event_loop();

  /* a child for each connection, the socket as its standard streams */
  int port, l = listener(&port, 8);
  struct sockaddr_in a = lo4(port);
  for (int round = 0; round < 3; round++) {
    int c = socket(AF_INET, SOCK_STREAM, 0);
    connect(c, SA(&a), sizeof a);
    int x = accept(l, 0, 0);
    fflush(stdout);
    pid_t pid = fork();
    if (pid == 0) {
      dup2(x, 0); dup2(x, 1);
      close(x); close(l); close(c);
      execl("/proc/self/exe", argv[0], "cat", (char *)0);
      _exit(127);
    }
    close(x);
    send(c, "through cat", 11, 0);
    char b[64] = {0};
    ssize_t n = recv(c, b, 11, MSG_WAITALL);
    shutdown(c, SHUT_WR);
    ssize_t end = recv(c, b + 20, 1, 0);
    int st = -1;
    waitpid(pid, &st, 0);
    printf("round %d: %zd '%s' end %zd child %d\n", round, n, b, end, WEXITSTATUS(st));
    close(c);
  }

  /* a connection handed to a worker started by exec */
  int ch[2];
  socketpair(AF_UNIX, SOCK_STREAM, 0, ch);
  fflush(stdout);
  pid_t pid = fork();
  if (pid == 0) {
    close(ch[0]); close(l);
    char num[12];
    snprintf(num, sizeof num, "%d", ch[1]);
    cloexec_off(ch[1]);
    execl("/proc/self/exe", argv[0], "worker", num, (char *)0);
    _exit(127);
  }
  close(ch[1]);
  int c = socket(AF_INET, SOCK_STREAM, 0);
  connect(c, SA(&a), sizeof a);
  int x = accept(l, 0, 0);
  send(c, "request", 7, 0);
  char ctl[CMSG_SPACE(sizeof(int))] = {0};
  struct iovec v = {"go", 2};
  struct msghdr h = {0};
  h.msg_iov = &v; h.msg_iovlen = 1; h.msg_control = ctl; h.msg_controllen = sizeof ctl;
  struct cmsghdr *cm = CMSG_FIRSTHDR(&h);
  cm->cmsg_level = SOL_SOCKET; cm->cmsg_type = SCM_RIGHTS; cm->cmsg_len = CMSG_LEN(sizeof(int));
  memcpy(CMSG_DATA(cm), &x, sizeof x);
  R("hand over", sendmsg(ch[0], &h, 0));
  close(x);
  char b[96] = {0};
  R("answer", recv(c, b, sizeof b - 1, 0));
  printf("'%s'\n", b);
  R("then end", recv(c, b, 1, 0));
  int st = -1;
  waitpid(pid, &st, 0);
  printf("worker %d\n", WEXITSTATUS(st));
  close(c); close(l); close(ch[0]);
  return 0;
}
