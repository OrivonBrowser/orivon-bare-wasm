// Abstract Unix socket names are bytes of a stated length, NULs among them: what a program bound is what it reads back.
// build: fork
// covers: f:bind f:connect f:getpeername f:getsockname
#define _GNU_SOURCE
#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
static void show(const char *what, int r, struct sockaddr_un *a, socklen_t n) {
  printf("%s %d len %d:", what, r, r ? errno : (int)(n - offsetof(struct sockaddr_un, sun_path)));
  if (!r) for (int i = 0; i < (int)(n - 2) && i < 12; i++) printf(" %02x", (unsigned char)a->sun_path[i]);
  printf("\n");
}
static void one(const char *name, int length) {
  struct sockaddr_un a = { .sun_family = AF_UNIX }, b; socklen_t n = sizeof b;
  memcpy(a.sun_path, name, length);
  int s = socket(AF_UNIX, SOCK_STREAM, 0), c = socket(AF_UNIX, SOCK_STREAM, 0);
  int r = bind(s, (void *)&a, offsetof(struct sockaddr_un, sun_path) + length);
  printf("bind %d\n", r);
  r = getsockname(s, (void *)&b, &n); show("name", r, &b, n);
  listen(s, 1); n = sizeof b;
  getsockname(s, (void *)&b, &n);
  printf("connect %d %d\n", connect(c, (void *)&b, n), errno == ECONNREFUSED);
  int t = accept(s, NULL, NULL); n = sizeof b; r = getpeername(c, (void *)&b, &n); show("peer", r, &b, n);
  close(t); close(s); close(c);
}
int main(void) {
  one("\0python-test-hello\0\xff", 20);
  one("\0python\0test\0", 13);
  struct sockaddr_un a = { .sun_family = AF_UNIX }, b; socklen_t n = sizeof b;
  int s = socket(AF_UNIX, SOCK_STREAM, 0);
  printf("autobind %d\n", bind(s, (void *)&a, sizeof(sa_family_t)));
  getsockname(s, (void *)&b, &n);
  printf("autobound length %d starts with nul %d\n", (int)(n - 2), b.sun_path[0] == 0);
  return 0;
}
