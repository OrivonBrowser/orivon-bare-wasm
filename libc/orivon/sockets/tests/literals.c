// Socket flags and shutdown()'s argument written as the numbers Linux gives them.
// covers: f:accept4 f:fcntl f:read f:send f:shutdown f:socketpair f:syscall
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/syscall.h>
#include <sys/un.h>
#include <unistd.h>

static void say(const char *what, long result) { printf("%s: %ld %s\n", what, result < 0 ? -1L : result, result < 0 ? strerror(errno) : ""); }

static void after(int how) {
  int ends[2];
  char c;
  socketpair(AF_UNIX, SOCK_STREAM, 0, ends);
  write(ends[1], "a", 1);
  int result = shutdown(ends[0], how);
  long reads = recv(ends[0], &c, 1, MSG_DONTWAIT), again = recv(ends[0], &c, 1, MSG_DONTWAIT);
  long writes = send(ends[0], "b", 1, MSG_NOSIGNAL);
  printf("shutdown %d: %d reads %ld %ld writes %ld %s\n", how, result, reads, again, writes < 0 ? -1L : writes, writes < 0 ? strerror(errno) : "");
  close(ends[0]);
  close(ends[1]);
}

int main(void) {
  printf("numbers %d %d %d %d %d\n", SHUT_RD, SHUT_WR, SHUT_RDWR, SOCK_NONBLOCK, SOCK_CLOEXEC);
  for (int how = 0; how <= 2; how++) after(how);
  int ends[2];
  say("shutdown 3", (socketpair(AF_UNIX, SOCK_STREAM, 0, ends), shutdown(ends[0], 3)));
  say("shutdown -1", shutdown(ends[0], -1));
  say("shutdown no fd", shutdown(999, 1));
  say("syscall shutdown", syscall(SYS_shutdown, ends[0], 1));
  say("sends", send(ends[0], "x", 1, MSG_NOSIGNAL));

  int fd = socket(AF_UNIX, SOCK_STREAM | 2048 | 524288, 0);
  printf("socket %d %d %d\n", fcntl(fd, 3) & 3, !!(fcntl(fd, 3) & 2048), fcntl(fd, 1));
  fd = socket(AF_INET, SOCK_DGRAM | 2048, 0);
  printf("udp %d %d\n", !!(fcntl(fd, 3) & 2048), fcntl(fd, 1));
  say("pair", socketpair(AF_UNIX, SOCK_STREAM | 2048, 0, ends));
  char c;
  say("empty", read(ends[0], &c, 1));
  fd = syscall(SYS_socket, AF_UNIX, SOCK_STREAM | 524288, 0);
  say("syscall socket", fcntl(fd, 1));

  struct sockaddr_un at = { .sun_family = AF_UNIX };
  strcpy(at.sun_path + 1, "literals");
  int listener = socket(AF_UNIX, SOCK_STREAM, 0), client = socket(AF_UNIX, SOCK_STREAM, 0);
  bind(listener, (void *)&at, sizeof at);
  listen(listener, 2);
  connect(client, (void *)&at, sizeof at);
  say("accept4 bad", accept4(listener, 0, 0, 64));
  int got = accept4(listener, 0, 0, 2048 | 524288);
  printf("accepted %d %d\n", !!(fcntl(got, 3) & 2048), fcntl(got, 1));
  return 0;
}
