// Control data: descriptors passed over a socket, who sent them, and what happens to the ones nobody takes.
// build: fork
// covers: f:getpid f:getuid f:lseek
#include <fcntl.h>
#include <sys/wait.h>
#include "common.h"

static int send_fds(int sock, const int *fds, int count, const char *text) {
  struct iovec iov = { (void *)text, strlen(text) };
  union { char bytes[CMSG_SPACE(sizeof(int) * 8)]; struct cmsghdr align; } control = { { 0 } };
  struct msghdr m = { 0 };
  m.msg_iov = &iov;
  m.msg_iovlen = 1;
  if (count) {
    m.msg_control = control.bytes;
    m.msg_controllen = CMSG_SPACE(sizeof(int) * count);
    struct cmsghdr *c = CMSG_FIRSTHDR(&m);
    c->cmsg_level = SOL_SOCKET;
    c->cmsg_type = SCM_RIGHTS;
    c->cmsg_len = CMSG_LEN(sizeof(int) * count);
    memcpy(CMSG_DATA(c), fds, sizeof(int) * count);
  }
  return sendmsg(sock, &m, 0);
}

static int receive(int sock, int *fds, int room, size_t space, int flags, const char *what) {
  char text[32] = { 0 };
  struct iovec iov = { text, sizeof text - 1 };
  union { char bytes[256]; struct cmsghdr align; } control;
  struct msghdr m = { 0 };
  m.msg_iov = &iov;
  m.msg_iovlen = 1;
  m.msg_control = control.bytes;
  m.msg_controllen = space;
  long got = recvmsg(sock, &m, flags);
  int count = 0;
  printf("%s: %ld \"%s\" flags%s", what, got < 0 ? -1 : got, got < 0 ? err() : text, m.msg_flags & MSG_CTRUNC ? " CTRUNC" : "");
  if (got >= 0)
    for (struct cmsghdr *c = CMSG_FIRSTHDR(&m); c; c = CMSG_NXTHDR(&m, c)) {
      if (c->cmsg_level == SOL_SOCKET && c->cmsg_type == SCM_RIGHTS) {
        count = (c->cmsg_len - CMSG_LEN(0)) / sizeof(int);
        memcpy(fds, CMSG_DATA(c), sizeof(int) * (count < room ? count : room));
        printf(", rights %d", count);
      } else if (c->cmsg_level == SOL_SOCKET && c->cmsg_type == SCM_CREDENTIALS) {
        struct ucred u;
        memcpy(&u, CMSG_DATA(c), sizeof u);
        printf(", creds pid %s uid %s", u.pid == getpid() ? "mine" : u.pid == getppid() ? "parent" : "child", u.uid == getuid() || (getuid() == 0 && u.uid == 1000) ? "ours" : "other");
      }
    }
  puts("");
  return count;
}

int main(void) {
  int pair[2], fds[8];
  socketpair(AF_UNIX, SOCK_STREAM, 0, pair);
  // A pipe's end goes to a child, which writes into it.
  int pipes[2];
  pipe(pipes);
  int file = open("passed.txt", O_CREAT | O_TRUNC | O_RDWR, 0600);
  write(file, "0123456789", 10);
  lseek(file, 4, SEEK_SET);
  pid_t child = fork();
  if (child == 0) {
    close(pair[0]);
    int got[2];
    int n = receive(pair[1], got, 2, CMSG_SPACE(sizeof(int) * 2), 0, "child received");
    if (n == 2) {
      write(got[0], "via child", 9);
      char rest[16] = { 0 };
      read(got[1], rest, 4);
      printf("child reads the file from %s\n", rest);
    }
    fflush(stdout);
    _exit(0);
  }
  close(pair[1]);
  int give[2] = { pipes[1], file };
  send_fds(pair[0], give, 2, "take");
  close(pipes[1]);
  int status;
  waitpid(child, &status, 0);
  char buffer[32] = { 0 };
  RESULT(read(pipes[0], buffer, sizeof buffer));
  printf("pipe says %s\n", buffer);
  RESULT(read(pipes[0], buffer, sizeof buffer));
  printf("shared offset %ld\n", (long)lseek(file, 0, SEEK_CUR));
  close(pair[0]);

  // A socket of the family, and a received descriptor with and without close-on-exec.
  socketpair(AF_UNIX, SOCK_DGRAM, 0, pair);
  int inner[2];
  socketpair(AF_UNIX, SOCK_STREAM, 0, inner);
  send_fds(pair[0], &inner[1], 1, "sock");
  receive(pair[1], fds, 8, 64, MSG_CMSG_CLOEXEC, "with cloexec");
  printf("cloexec %d\n", !!(fcntl(fds[0], F_GETFD) & FD_CLOEXEC));
  write(fds[0], "through", 7);
  memset(buffer, 0, sizeof buffer);
  RESULT(read(inner[0], buffer, sizeof buffer));
  printf("%s\n", buffer);
  close(fds[0]);

  // Room for too few, and none at all: what does not fit is closed.
  int two[2];
  pipe(two);
  int three[3] = { two[1], two[1], two[1] };
  send_fds(pair[0], three, 3, "three");
  int n = receive(pair[1], fds, 8, CMSG_LEN(sizeof(int)), 0, "room for one");
  for (int i = 0; i < n; i++) close(fds[i]);
  send_fds(pair[0], three, 1, "none");
  receive(pair[1], fds, 8, 0, 0, "no room");
  send_fds(pair[0], three, 1, "plain");
  RESULT(read(pair[1], buffer, sizeof buffer));
  close(two[1]);
  RESULT(read(two[0], buffer, 1));
  // One nobody receives goes with the socket.
  pipe(two);
  send_fds(pair[0], &two[1], 1, "lost");
  close(two[1]);
  close(pair[0]);
  close(pair[1]);
  RESULT(read(two[0], buffer, 1));

  // A stream stops after what carried descriptors.
  socketpair(AF_UNIX, SOCK_STREAM, 0, pair);
  send_fds(pair[0], 0, 0, "aa");
  int zero = open("/dev/null", O_RDONLY);
  send_fds(pair[0], &zero, 1, "bb");
  send_fds(pair[0], 0, 0, "cc");
  n = receive(pair[1], fds, 8, 64, 0, "first");
  receive(pair[1], fds, 8, 64, 0, "second");
  // An invalid descriptor.
  int bad = 500;
  RESULT(send_fds(pair[0], &bad, 1, "x"));

  // Credentials, asked for.
  int one = 1;
  RESULT(setsockopt(pair[1], SOL_SOCKET, SO_PASSCRED, &one, sizeof one));
  send_fds(pair[0], 0, 0, "who");
  receive(pair[1], fds, 8, 64, 0, "with creds");
  struct ucred u;
  socklen_t length = sizeof u;
  getsockopt(pair[0], SOL_SOCKET, SO_PEERCRED, &u, &length);
  printf("peer pid mine %d uid ours %d len %d\n", u.pid == getpid(), u.uid == getuid() || (getuid() == 0 && u.uid == 1000), (int)length);
  fflush(stdout);
  child = fork();
  if (child == 0) {
    send_fds(pair[0], 0, 0, "kid");
    _exit(0);
  }
  waitpid(child, &status, 0);
  receive(pair[1], fds, 8, 64, 0, "from a child");
  unlink("passed.txt");
  return 0;
}
