// The ioctl requests every file has, and what an unknown one and a bad descriptor answer.
// covers: f:fcntl f:ioctl f:pipe f:socketpair
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

static void waiting(const char *what, int fd) {
  int count = -1;
  errno = 0;
  int answer = ioctl(fd, FIONREAD, &count);
  if (answer == 0) printf("%s waiting: %d\n", what, count);
  else printf("%s waiting: ENOTTY %d\n", what, errno == ENOTTY);
}

int main(void) {
  int ends[2], pair[2], on = 1, off = 0;
  char byte[16];
  if (pipe(ends) != 0 || socketpair(AF_UNIX, SOCK_STREAM, 0, pair) != 0) return 1;
  waiting("empty pipe", ends[0]);
  write(ends[1], "hello", 5);
  waiting("pipe", ends[0]);
  waiting("pipe as TIOCINQ", ends[0]);
  write(pair[1], "abc", 3);
  waiting("socket", pair[0]);
  int file = open("ioctl.tmp", O_RDWR | O_CREAT | O_TRUNC, 0600);
  write(file, "0123456789", 10);
  lseek(file, 4, SEEK_SET);
  waiting("file", file);
  unlink("ioctl.tmp");

  printf("FIONBIO on: %d\n", ioctl(ends[0], FIONBIO, &on));
  printf("O_NONBLOCK set: %d\n", (fcntl(ends[0], F_GETFL) & O_NONBLOCK) != 0);
  read(ends[0], byte, sizeof byte);
  errno = 0;
  ssize_t got = read(ends[0], byte, sizeof byte);
  printf("empty read: %d EAGAIN %d\n", (int) got, errno == EAGAIN);
  printf("FIONBIO off: %d\n", ioctl(ends[0], FIONBIO, &off));
  printf("O_NONBLOCK set: %d\n", (fcntl(ends[0], F_GETFL) & O_NONBLOCK) != 0);

  printf("FIOCLEX: %d\n", ioctl(ends[0], FIOCLEX));
  printf("close on exec: %d\n", fcntl(ends[0], F_GETFD) & FD_CLOEXEC);
  printf("FIONCLEX: %d\n", ioctl(ends[0], FIONCLEX));
  printf("close on exec: %d\n", fcntl(ends[0], F_GETFD) & FD_CLOEXEC);
  printf("FIOASYNC: %d %d\n", ioctl(pair[0], FIOASYNC, &on), ioctl(pair[0], FIOASYNC, &off));

  errno = 0;
  int answer = ioctl(ends[0], 0x12345, &on);
  printf("unknown request: %d ENOTTY %d\n", answer, errno == ENOTTY);
  errno = 0;
  answer = ioctl(999, FIONBIO, &on);
  printf("bad descriptor: %d EBADF %d\n", answer, errno == EBADF);
  return 0;
}
