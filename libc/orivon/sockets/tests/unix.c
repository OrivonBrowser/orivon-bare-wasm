// Unix sockets by path and by abstract name: stream, datagrams and SOCK_SEQPACKET, the errors programs check, and fork.
// build: fork
// covers: f:bind f:close f:connect
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/wait.h>
#include "common.h"

static int make(int type, const char *path) {
  struct sockaddr_un a;
  socklen_t n = unix_name(&a, path);
  int fd = socket(AF_UNIX, type, 0);
  if (bind(fd, (struct sockaddr *)&a, n) < 0) { printf("bind %s: %s\n", path, err()); exit(1); }
  return fd;
}
static int dial(int type, const char *path) {
  struct sockaddr_un a;
  socklen_t n = unix_name(&a, path);
  int fd = socket(AF_UNIX, type, 0);
  if (connect(fd, (struct sockaddr *)&a, n) < 0) { printf("connect %s: %s\n", path, err()); close(fd); return -1; }
  return fd;
}

int main(void) {
  struct sockaddr_un a;
  socklen_t n;
  char buffer[64];
  signal(SIGPIPE, SIG_IGN);
  unlink("sock");
  int server = make(SOCK_STREAM, "sock");
  struct stat st;
  RESULT(stat("sock", &st));
  printf("is socket %d, is file %d\n", S_ISSOCK(st.st_mode), S_ISREG(st.st_mode));
  RESULT(open("sock", O_RDONLY));
  n = unix_name(&a, "sock");
  int other = socket(AF_UNIX, SOCK_STREAM, 0);
  RESULT(bind(other, (struct sockaddr *)&a, n));
  RESULT(connect(other, (struct sockaddr *)&a, n));
  RESULT(listen(server, 4));
  show_name("server name", getsockname, server);
  show_name("unbound name", getsockname, other);
  RESULT(connect(other, (struct sockaddr *)&a, n));
  RESULT(connect(other, (struct sockaddr *)&a, n));
  struct pollfd p = { server, POLLIN, 0 };
  RESULT(poll(&p, 1, 1000));
  struct sockaddr_un from;
  socklen_t from_length = sizeof from;
  int accepted = accept(server, (struct sockaddr *)&from, &from_length);
  printf("accepted %d, from length %d\n", accepted >= 0, (int)from_length);
  show_name("accepted name", getsockname, accepted);
  show_name("accepted peer", getpeername, accepted);
  show_name("client peer", getpeername, other);
  RESULT(write(other, "hello", 5));
  RESULT(read(accepted, buffer, sizeof buffer));
  RESULT(write(accepted, "world!", 6));
  RESULT(recv(other, buffer, 3, MSG_PEEK));
  RESULT(recv(other, buffer, sizeof buffer, 0));
  RESULT(recv(other, buffer, sizeof buffer, MSG_DONTWAIT));
  RESULT(send(other, "x", 1, 0));
  RESULT(sendto(other, "x", 1, 0, (struct sockaddr *)&a, n));
  close(accepted);
  RESULT(recv(other, buffer, sizeof buffer, 0));
  RESULT(write(other, "late", 4));
  close(other);
  // Nobody listens once the socket closes, and the file stays.
  close(server);
  RESULT(stat("sock", &st));
  printf("still a socket %d\n", S_ISSOCK(st.st_mode));
  dial(SOCK_STREAM, "sock");
  RESULT(rename("sock", "sock2"));
  dial(SOCK_STREAM, "sock");
  RESULT(unlink("sock2"));
  dial(SOCK_STREAM, "sock2");

  // A rename keeps a listener; an unlink loses its name and another may take it.
  server = make(SOCK_STREAM, "r1");
  listen(server, 1);
  RESULT(rename("r1", "r2"));
  other = dial(SOCK_STREAM, "r2");
  printf("through the new name %d\n", other >= 0);
  close(other);
  unlink("r2");
  int second = make(SOCK_STREAM, "r2");
  printf("name taken again %d\n", second >= 0);
  close(second);
  close(server);
  unlink("r2");

  // Datagrams.
  unlink("d1");
  unlink("d2");
  int d1 = make(SOCK_DGRAM, "d1");
  int d2 = socket(AF_UNIX, SOCK_DGRAM, 0);
  n = unix_name(&a, "d1");
  RESULT(sendto(d2, "one", 3, 0, (struct sockaddr *)&a, n));
  RESULT(sendto(d2, "three", 5, 0, (struct sockaddr *)&a, n));
  from_length = sizeof from;
  RESULT(recvfrom(d1, buffer, 2, MSG_TRUNC, (struct sockaddr *)&from, &from_length));
  printf("unbound sender length %d\n", (int)from_length);
  RESULT(recv(d1, buffer, sizeof buffer, 0));
  RESULT(send(d2, "x", 1, 0));
  n = unix_name(&a, "d2");
  bind(d2, (struct sockaddr *)&a, n);
  n = unix_name(&a, "d1");
  RESULT(connect(d2, (struct sockaddr *)&a, n));
  RESULT(send(d2, "named", 5, 0));
  from_length = sizeof from;
  RESULT(recvfrom(d1, buffer, sizeof buffer, 0, (struct sockaddr *)&from, &from_length));
  printf("from %s\n", from.sun_path);
  RESULT(sendto(d1, "back", 4, 0, (struct sockaddr *)&from, from_length));
  RESULT(recv(d2, buffer, sizeof buffer, 0));
  close(d1);
  RESULT(send(d2, "gone", 4, 0));
  close(d2);

  // SOCK_SEQPACKET keeps the boundaries of a connection.
  int pair[2];
  RESULT(socketpair(AF_UNIX, SOCK_SEQPACKET, 0, pair));
  write(pair[0], "ab", 2);
  write(pair[0], "cde", 3);
  struct iovec iov = { buffer, sizeof buffer };
  struct msghdr m = { 0 };
  m.msg_iov = &iov;
  m.msg_iovlen = 1;
  long got = recvmsg(pair[1], &m, 0);
  printf("seqpacket %ld eor %d\n", got, !!(m.msg_flags & MSG_EOR));
  RESULT(read(pair[1], buffer, 1));
  RESULT(recv(pair[1], buffer, sizeof buffer, MSG_DONTWAIT));
  int type;
  socklen_t type_length = sizeof type;
  getsockopt(pair[0], SOL_SOCKET, SO_TYPE, &type, &type_length);
  printf("type is seqpacket %d\n", type == SOCK_SEQPACKET);
  close(pair[1]);
  RESULT(write(pair[0], "x", 1));
  RESULT(read(pair[0], buffer, 1));
  close(pair[0]);
  unlink("sq");
  server = make(SOCK_SEQPACKET, "sq");
  listen(server, 1);
  dial(SOCK_STREAM, "sq");
  other = dial(SOCK_SEQPACKET, "sq");
  accepted = accept(server, 0, 0);
  write(other, "packet", 6);
  RESULT(read(accepted, buffer, sizeof buffer));
  close(other);
  close(accepted);
  close(server);

  // Abstract names, and a connection a child makes.
  server = make(SOCK_STREAM, "@orivon-abstract");
  listen(server, 1);
  show_name("abstract server", getsockname, server);
  fflush(stdout);
  pid_t child = fork();
  if (child == 0) {
    int fd = dial(SOCK_STREAM, "@orivon-abstract");
    show_name("child peer", getpeername, fd);
    write(fd, "from child", 10);
    close(fd);
    _exit(0);
  }
  accepted = accept4(server, 0, 0, SOCK_CLOEXEC | SOCK_NONBLOCK);
  int status;
  waitpid(child, &status, 0);
  printf("cloexec %d nonblock %d\n", !!(fcntl(accepted, F_GETFD) & FD_CLOEXEC), !!(fcntl(accepted, F_GETFL) & O_NONBLOCK));
  RESULT(read(accepted, buffer, sizeof buffer));
  close(accepted);
  close(server);
  dial(SOCK_STREAM, "@orivon-abstract");
  // Autobind.
  int auto1 = socket(AF_UNIX, SOCK_DGRAM, 0);
  a.sun_family = AF_UNIX;
  RESULT(bind(auto1, (struct sockaddr *)&a, sizeof(sa_family_t)));
  struct sockaddr_un own;
  socklen_t own_length = sizeof own;
  getsockname(auto1, (struct sockaddr *)&own, &own_length);
  printf("autobound abstract %d length %d\n", own.sun_path[0] == 0, (int)own_length);
  // Non-blocking accept and connect errors.
  server = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0);
  unlink("nb");
  n = unix_name(&a, "nb");
  bind(server, (struct sockaddr *)&a, n);
  listen(server, 0);
  RESULT(accept(server, 0, 0));
  RESULT(connect(socket(AF_UNIX, SOCK_STREAM, 0), (struct sockaddr *)&a, n));
  int extra = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0);
  RESULT(connect(extra, (struct sockaddr *)&a, n));
  RESULT(listen(socket(AF_UNIX, SOCK_DGRAM, 0), 1));
  RESULT(socket(AF_UNIX, SOCK_STREAM, 6));
  RESULT(socket(AF_INET, SOCK_RAW, 1));
  RESULT(socket(AF_INET, SOCK_STREAM, 17));
  RESULT(socket(99, SOCK_STREAM, 0));
  unlink("nb");
  return 0;
}
