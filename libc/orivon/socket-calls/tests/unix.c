// covers: f:socket f:socketpair f:sendmsg f:recvmsg f:bind f:listen f:connect f:accept o:AF_UNIX o:AF_LOCAL o:AF_FILE o:143 o:144 o:145 b:33 b:34 o:cmsghdr o:SO_PEERCRED o:SO_DOMAIN o:SO_TYPE o:SO_PROTOCOL o:SO_ACCEPTCONN w:sock_pair o:MSG_CMSG_CLOEXEC o:MSG_CTRUNC o:MSG_EOR o:MSG_TRUNC
// build: fork
#include "t.h"
#include <sys/stat.h>
#include <sys/wait.h>

static socklen_t addr(struct sockaddr_un *a, const char *path, int abstract) {
  memset(a, 0, sizeof *a);
  a->sun_family = AF_UNIX;
  if (!abstract) { strcpy(a->sun_path, path); return offsetof(struct sockaddr_un, sun_path) + strlen(path) + 1; }
  strcpy(a->sun_path + 1, path);
  return offsetof(struct sockaddr_un, sun_path) + 1 + strlen(path);
}

static int send_fds(int s, const int *fds, int n, const char *text) {
  char ctl[CMSG_SPACE(8 * sizeof(int))] = {0};
  struct iovec v = {(void *)text, strlen(text)};
  struct msghdr h = {0};
  h.msg_iov = &v; h.msg_iovlen = 1;
  if (n) {
    h.msg_control = ctl; h.msg_controllen = CMSG_SPACE(n * sizeof(int));
    struct cmsghdr *c = CMSG_FIRSTHDR(&h);
    c->cmsg_level = SOL_SOCKET; c->cmsg_type = SCM_RIGHTS; c->cmsg_len = CMSG_LEN(n * sizeof(int));
    memcpy(CMSG_DATA(c), fds, n * sizeof(int));
  }
  return sendmsg(s, &h, 0);
}
static int recv_fds(int s, int *fds, int room, size_t ctlroom, int flags, const char *label) {
  char ctl[256], text[64] = {0};
  struct iovec v = {text, sizeof text - 1};
  struct msghdr h = {0};
  h.msg_iov = &v; h.msg_iovlen = 1; h.msg_control = ctl; h.msg_controllen = ctlroom;
  ssize_t r = recvmsg(s, &h, flags);
  if (r < 0) { printf("%s: %s\n", label, en(errno)); return 0; }
  int n = 0;
  for (struct cmsghdr *c = CMSG_FIRSTHDR(&h); c; c = CMSG_NXTHDR(&h, c)) {
    if (c->cmsg_level == SOL_SOCKET && c->cmsg_type == SCM_RIGHTS) {
      n = (c->cmsg_len - CMSG_LEN(0)) / sizeof(int);
      memcpy(fds, CMSG_DATA(c), (n < room ? n : room) * sizeof(int));
    } else if (c->cmsg_level == SOL_SOCKET && c->cmsg_type == SCM_CREDENTIALS) {
      struct ucred u;
      memcpy(&u, CMSG_DATA(c), sizeof u);
      printf("  credentials: pid set %d, uid %d gid %d, pid is mine %d\n", u.pid > 0, u.uid == getuid(), u.gid == getgid(), u.pid == getpid());
    } else printf("  level %d type %d\n", c->cmsg_level, c->cmsg_type);
  }
  printf("%s: %zd '%s' files %d ctrunc %d trunc %d eor %d cloexec-flag %d\n", label, r, text, n, !!(h.msg_flags & MSG_CTRUNC), !!(h.msg_flags & MSG_TRUNC),
         !!(h.msg_flags & MSG_EOR), !!(h.msg_flags & MSG_CMSG_CLOEXEC));
  return n;
}

static void types(void) {
  int sp[2], kind[3] = {SOCK_STREAM, SOCK_DGRAM, SOCK_SEQPACKET};
  const char *names[3] = {"stream", "dgram", "seqpacket"};
  for (int k = 0; k < 3; k++) {
    char b[64] = {0};
    printf("-- %s\n", names[k]);
    R("socketpair", socketpair(AF_UNIX, kind[k], 0, sp));
    printf("type right %d domain %d protocol %d accept %d\n", geti(sp[0], SOL_SOCKET, SO_TYPE) == kind[k], geti(sp[0], SOL_SOCKET, SO_DOMAIN) == AF_UNIX, geti(sp[0], SOL_SOCKET, SO_PROTOCOL), geti(sp[0], SOL_SOCKET, SO_ACCEPTCONN));
    R("send one", send(sp[0], "one", 3, 0));
    R("send two", send(sp[0], "three", 5, 0));
    R("recv 2 bytes", recv(sp[1], b, 2, 0));
    memset(b, 0, sizeof b);
    R("recv next", recv(sp[1], b, sizeof b - 1, MSG_DONTWAIT));
    printf("'%s'\n", b);
    R("recv third", recv(sp[1], b, sizeof b - 1, MSG_DONTWAIT));
    R("empty message", send(sp[0], "", 0, 0));
    R("recv it", recv(sp[1], b, sizeof b, MSG_DONTWAIT));
    R("write back", write(sp[1], "back", 4));
    memset(b, 0, sizeof b);
    R("read", read(sp[0], b, sizeof b - 1));
    send(sp[0], "abcdef", 6, 0);
    R("peek trunc", recv(sp[1], b, 2, MSG_PEEK | MSG_TRUNC));
    R("trunc", recv(sp[1], b, 2, MSG_TRUNC));
    R("left", recv(sp[1], b, 10, MSG_DONTWAIT));
    send(sp[0], "abcdef", 6, 0);
    int fds[8];
    recv_fds(sp[1], fds, 0, 0, 0, "recvmsg whole");
    send(sp[0], "abcdef", 6, 0);
    struct iovec v = {b, 2};
    struct msghdr h = {0};
    h.msg_iov = &v; h.msg_iovlen = 1;
    R("recvmsg short", recvmsg(sp[1], &h, 0));
    printf("trunc flag %d\n", !!(h.msg_flags & MSG_TRUNC));
    while (recv(sp[1], b, 10, MSG_DONTWAIT) > 0) ;
    R("shutdown wr", shutdown(sp[0], SHUT_WR));
    R("peer reads end", recv(sp[1], b, 10, MSG_DONTWAIT));
    R("send after shut", send(sp[0], "x", 1, MSG_NOSIGNAL));
    close(sp[0]);
    R("peer reads after close", recv(sp[1], b, 10, MSG_DONTWAIT));
    R("send to closed", send(sp[1], "x", 1, MSG_NOSIGNAL));
    ev("poll after close", sp[1], POLLIN | POLLOUT | POLLRDHUP, 0);
    close(sp[1]);
  }
  R("socketpair inet", socketpair(AF_INET, SOCK_STREAM, 0, sp));
  R("socketpair bad type", socketpair(AF_UNIX, SOCK_RAW + 40, 0, sp));
  R("socketpair bad protocol", socketpair(AF_UNIX, SOCK_STREAM, 6, sp));
  R("socketpair nonblock", socketpair(AF_LOCAL, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0, sp));
  printf("flags %d %d\n", !!(fcntl(sp[1], F_GETFL) & O_NONBLOCK), !!(fcntl(sp[1], F_GETFD) & FD_CLOEXEC));
  close(sp[0]); close(sp[1]);
}

static void named(int type, const char *path, int abstract) {
  struct sockaddr_un a, got;
  socklen_t len = addr(&a, path, abstract), n;
  printf("== named %s abstract %d\n", type == SOCK_STREAM ? "stream" : "seqpacket", abstract);
  int l = socket(AF_UNIX, type, 0);
  R("connect before", connect(l, SA(&a), len));
  R("bind", bind(l, SA(&a), len));
  struct stat st;
  if (!abstract) { R("stat", stat(path, &st)); printf("is a socket %d\n", S_ISSOCK(st.st_mode)); }
  int other = socket(AF_UNIX, type, 0);
  R("bind again elsewhere", bind(other, SA(&a), len));
  if (abstract) R("bind twice", bind(l, SA(&a), len));
  n = sizeof got;
  memset(&got, 0, sizeof got);
  getsockname(l, SA(&got), &n);
  printf("name len right %d same %d\n", n == len, !memcmp(&a, &got, len));
  R("listen", listen(l, 4));
  if (fork() == 0) {
    int c = socket(AF_UNIX, type, 0);
    if (connect(c, SA(&a), len)) _exit(1);
    send(c, "from child", 10, 0);
    char b[32] = {0};
    if (recv(c, b, sizeof b, 0) != 5) _exit(2);
    struct ucred u;
    socklen_t un = sizeof u;
    if (getsockopt(c, SOL_SOCKET, SO_PEERCRED, &u, &un) || u.pid != getppid()) _exit(3);
    _exit(0);
  }
  n = sizeof got;
  memset(&got, 0, sizeof got);
  int x = accept(l, SA(&got), &n);
  OK("accept", x);
  printf("peer unnamed len %d family %d\n", (int)n, got.sun_family == AF_UNIX);
  n = sizeof got;
  getpeername(x, SA(&got), &n);
  printf("getpeername len %d\n", (int)n);
  n = sizeof got;
  getsockname(x, SA(&got), &n);
  printf("accepted name is the listener's %d\n", n == len && !memcmp(&a, &got, len));
  struct ucred u = {0};
  socklen_t un = sizeof u;
  R("peercred", getsockopt(x, SOL_SOCKET, SO_PEERCRED, &u, &un));
  printf("child's pid %d uid %d len %d\n", u.pid > 0 && u.pid != getpid(), u.uid == getuid(), un == sizeof u);
  char b[32] = {0};
  R("recv", recv(x, b, sizeof b - 1, 0));
  printf("'%s'\n", b);
  send(x, "reply", 5, 0);
  int st2;
  wait(&st2);
  printf("child exit %d\n", WEXITSTATUS(st2));
  close(x); close(l); close(other);
  int late = socket(AF_UNIX, type, 0);
  R("connect after close", connect(late, SA(&a), len));
  if (!abstract) {
    R("bind over the file", bind(late, SA(&a), len));
    R("unlink", unlink(path));
    R("bind after unlink", bind(late, SA(&a), len));
    unlink(path);
  } else R("abstract name is free", bind(late, SA(&a), len));
  close(late);
}

static void passing(void) {
  int sp[2], p[2], fds[8];
  socketpair(AF_UNIX, SOCK_STREAM, 0, sp);
  R("pipe", pipe(p));
  int f = open("passed.txt", O_CREAT | O_RDWR | O_TRUNC, 0600);
  write(f, "0123456789", 10);
  lseek(f, 4, SEEK_SET);
  int tc, ts;
  tcp_pair(&tc, &ts);
  if (fork() == 0) {
    close(sp[0]);
    int got[8];
    if (recv_fds(sp[1], got, 8, CMSG_SPACE(8 * sizeof(int)), MSG_CMSG_CLOEXEC, "child receives") != 3) _exit(1);
    char b[16] = {0};
    if (!(fcntl(got[0], F_GETFD) & FD_CLOEXEC)) _exit(2);
    if (read(got[0], b, 3) != 3) _exit(3);
    printf("child reads the file from the shared offset: %s\n", b);
    if (write(got[1], "through the pipe", 16) != 16) _exit(4);
    if (send(got[2], "through tcp", 11, 0) != 11) _exit(5);
    fflush(stdout);
    _exit(0);
  }
  fflush(stdout);
  int three[3] = {f, p[1], tc};
  int sent3 = send_fds(sp[0], three, 3, "files");
  close(p[1]); close(tc);
  int st;
  wait(&st);
  printf("child exit %d, sent %d\n", WEXITSTATUS(st), sent3);
  printf("offset moved to %ld\n", (long)lseek(f, 0, SEEK_CUR));
  char b[40] = {0};
  R("pipe read", read(p[0], b, sizeof b - 1));
  printf("'%s'\n", b);
  R("pipe end once the child is gone", read(p[0], b, sizeof b - 1));
  memset(b, 0, sizeof b);
  R("tcp read", recv(ts, b, sizeof b - 1, 0));
  printf("'%s'\n", b);
  R("tcp end", recv(ts, b, sizeof b - 1, 0));
  close(p[0]); close(ts); close(f);

  /* without a control buffer, or with a short one, the files are dropped and the flag says so */
  R("pipe", pipe(p));
  int two[2] = {p[1], p[1]};
  send_fds(sp[0], two, 2, "x");
  recv_fds(sp[1], fds, 8, 0, 0, "no room at all");
  send_fds(sp[0], two, 2, "y");
  int got = recv_fds(sp[1], fds, 8, CMSG_LEN(sizeof(int)), 0, "room for one");
  for (int i = 0; i < got; i++) close(fds[i]);
  send_fds(sp[0], two, 2, "z");
  R("plain recv drops them", recv(sp[1], b, 8, 0));
  close(p[1]);
  R("no writer is left", read(p[0], b, 1));
  close(p[0]);

  /* a socket passed over itself, and a bad descriptor */
  int bad = 999;
  R("send a bad descriptor", send_fds(sp[0], &bad, 1, "no"));
  int self = sp[0];
  R("send itself", send_fds(sp[0], &self, 1, "me"));
  got = recv_fds(sp[1], fds, 8, CMSG_SPACE(sizeof(int)), 0, "got itself");
  if (got) { R("write on the copy", write(fds[0], "w", 1)); R("read it", read(sp[1], b, 4)); close(fds[0]); }

  /* files ride with the first byte; a read stops before the next file */
  int one = 0;
  send_fds(sp[0], &one, 1, "aa");
  write(sp[0], "bb", 2);
  got = recv_fds(sp[1], fds, 8, CMSG_SPACE(sizeof(int)), 0, "first with its file");
  for (int i = 0; i < got; i++) close(fds[i]);

  /* credentials */
  while (recv(sp[1], b, 8, MSG_DONTWAIT) > 0) ;
  R("passcred", setsockopt(sp[1], SOL_SOCKET, SO_PASSCRED, &(int){1}, 4));
  R("passcred reads", geti(sp[1], SOL_SOCKET, SO_PASSCRED));
  send(sp[0], "who", 3, 0);
  recv_fds(sp[1], fds, 8, 128, 0, "with credentials");
  close(sp[0]); close(sp[1]);

  /* datagrams by name */
  struct sockaddr_un a, c, from;
  socklen_t al = addr(&a, "dg.a", 0), cl = addr(&c, "dg.c", 0), fl = sizeof from;
  int d = socket(AF_UNIX, SOCK_DGRAM, 0), e = socket(AF_UNIX, SOCK_DGRAM, 0);
  unlink("dg.a"); unlink("dg.c");
  bind(d, SA(&a), al);
  R("to a name", sendto(e, "hi", 2, 0, SA(&a), al));
  R("recvfrom unnamed", recvfrom(d, b, 8, 0, SA(&from), &fl));
  printf("from len %d\n", (int)fl);
  bind(e, SA(&c), cl);
  sendto(e, "yo", 2, 0, SA(&a), al);
  fl = sizeof from;
  R("recvfrom named", recvfrom(d, b, 8, 0, SA(&from), &fl));
  printf("from %s\n", from.sun_path);
  R("to nobody", sendto(e, "hi", 2, 0, SA(&c), 2 + 3));
  close(d);
  R("to a closed one", sendto(e, "hi", 2, 0, SA(&a), al));
  unlink("dg.a");
  R("to a missing one", sendto(e, "hi", 2, 0, SA(&a), al));
  R("unconnected send", send(e, "hi", 2, 0));
  close(e);
  unlink("dg.c");
  static char big[300000];
  socketpair(AF_UNIX, SOCK_DGRAM, 0, sp);
  R("datagram 100000", send(sp[0], big, 100000, MSG_DONTWAIT));
  R("arrives", recv(sp[1], big, sizeof big, MSG_DONTWAIT));
  R("datagram 300000", send(sp[0], big, 300000, MSG_DONTWAIT));
  int count = 0;
  while (count < 100000 && send(sp[0], big, 1000, MSG_DONTWAIT) == 1000) count++;
  printf("queue fills: %s, after some %d\n", en(errno), count > 0 && count < 100000);
  close(sp[0]); close(sp[1]);
}

int main(void) {
  signal(SIGPIPE, SIG_IGN);
  setvbuf(stdout, 0, _IOLBF, 0);
  types();
  fflush(stdout);
  unlink("s.sock");
  named(SOCK_STREAM, "s.sock", 0);
  fflush(stdout);
  named(SOCK_SEQPACKET, "q.sock", 0);
  fflush(stdout);
  named(SOCK_STREAM, "orivon-test-abstract", 1);
  fflush(stdout);
  passing();
  unlink("passed.txt");
  return 0;
}
