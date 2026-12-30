// What accept answers a descriptor that only names a file, and what is no socket.
// build: eh
// covers: f:accept
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>

static const char *err(long result) {
  return result >= 0 ? "ok" : errno == EBADF ? "EBADF" : errno == ENOTSOCK ? "ENOTSOCK" : errno == EINVAL ? "EINVAL" : "other";
}

int main(void) {
  close(open("/tmp/accept-path", O_CREAT | O_WRONLY, 0600));
  int path = open("/tmp/accept-path", O_PATH), file = open("/tmp/accept-path", O_RDONLY);
  printf("accept O_PATH %s\n", err(accept(path, 0, 0)));
  printf("accept4 O_PATH %s\n", err(accept4(path, 0, 0, 0)));
  printf("listen O_PATH %s\n", err(listen(path, 1)));
  printf("recv O_PATH %s\n", err(recv(path, &file, 1, 0)));
  printf("send O_PATH %s\n", err(send(path, &file, 1, 0)));
  printf("accept a file %s\n", err(accept(file, 0, 0)));
  printf("accept what is closed %s\n", err(accept(88, 0, 0)));
  return 0;
}
