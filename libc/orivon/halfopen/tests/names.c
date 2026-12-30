// What a socket says of itself where two calls name one thing: the device it is kept to, a name it is bound to already, and a read of nothing.
// covers: o:SO_BINDTODEVICE o:SO_BINDTOIFINDEX f:bind f:recv f:read
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <stddef.h>
#include <poll.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

static const char *err (int r) { return r >= 0 ? "ok" : errno == EINVAL ? "EINVAL" : errno == EADDRINUSE ? "EADDRINUSE" : errno == EAGAIN ? "EAGAIN" : errno == ENOPROTOOPT ? "ENOPROTOOPT" : strerror(errno); }

static void device (int s, const char *after) {
  char name[16] = "?"; socklen_t n = sizeof name; int index = -1; socklen_t m = sizeof index;
  int a = getsockopt(s, SOL_SOCKET, SO_BINDTODEVICE, name, &n), b = getsockopt(s, SOL_SOCKET, SO_BINDTOIFINDEX, &index, &m);
  printf("%s: device %s \"%.*s\" %u, index %s %s\n", after, err(a), n ? (int)n - 1 : 0, name, (unsigned)n, err(b), index == 0 ? "0" : index == 1 ? "1" : "other");
}

static int name (int s, const char *path, int abstract) {
  struct sockaddr_un a = { .sun_family = AF_UNIX }; size_t n = strlen(path);
  memcpy(a.sun_path + abstract, path, n);
  return bind(s, (void *)&a, offsetof(struct sockaddr_un, sun_path) + abstract + n + !abstract);
}

static int other;
static void *later (void *arg) { (void)arg; struct timespec t = { 0, 200 * 1000 * 1000 }; nanosleep(&t, 0); send(other, "x", 1, 0); return 0; }

int main (void) {
  int s = socket(AF_INET, SOCK_STREAM, 0), index = 1;
  device(s, "new");
  printf("set lo: %s\n", err(setsockopt(s, SOL_SOCKET, SO_BINDTODEVICE, "lo", 3))); device(s, "after lo");
  index = 0; printf("set index 0: %s\n", err(setsockopt(s, SOL_SOCKET, SO_BINDTOIFINDEX, &index, sizeof index))); device(s, "after index 0");
  index = 1; printf("set index 1: %s\n", err(setsockopt(s, SOL_SOCKET, SO_BINDTOIFINDEX, &index, sizeof index))); device(s, "after index 1");
  printf("set none: %s\n", err(setsockopt(s, SOL_SOCKET, SO_BINDTODEVICE, "", 0))); device(s, "after none");
  close(s);

  unlink("one"); unlink("two");
  int u = socket(AF_UNIX, SOCK_STREAM, 0);
  printf("bind one: %s\n", err(name(u, "one", 0)));
  printf("bind one again: %s\n", err(name(u, "one", 0)));
  printf("bind two: %s\n", err(name(u, "two", 0)));
  printf("two is %s\n", access("two", F_OK) == 0 ? "there" : "not there");
  printf("bind abstract: %s\n", err(name(u, "halfopen-other", 1)));
  sa_family_t only = AF_UNIX; printf("bind to any name: %s\n", err(bind(u, (void *)&only, sizeof only)));
  struct sockaddr_un is; socklen_t n = sizeof is; getsockname(u, (void *)&is, &n); printf("still %s\n", is.sun_path);
  close(u);
  u = socket(AF_UNIX, SOCK_STREAM, 0);
  printf("bind one, left behind: %s\n", err(name(u, "one", 0)));
  printf("bind abstract: %s\n", err(name(u, "halfopen-mine", 1)));
  printf("bind it again: %s\n", err(name(u, "halfopen-mine", 1)));
  close(u); unlink("one");

  int l = socket(AF_INET, SOCK_STREAM, 0); struct sockaddr_in a = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
  bind(l, (void *)&a, sizeof a); listen(l, 1); n = sizeof a; getsockname(l, (void *)&a, &n);
  int c = socket(AF_INET, SOCK_STREAM, 0); connect(c, (void *)&a, sizeof a); other = accept(l, 0, 0);
  char b[8];
  printf("recv 0, nothing there, DONTWAIT: %s\n", err((int)recv(c, b, 0, MSG_DONTWAIT)));
  printf("read 0, nothing there: %d\n", (int)read(c, b, 0));
  pthread_t t; struct timespec from, to; pthread_create(&t, 0, later, 0); clock_gettime(CLOCK_MONOTONIC, &from);
  int r = (int)recv(c, b, 0, 0); clock_gettime(CLOCK_MONOTONIC, &to); pthread_join(t, 0);
  long ms = (to.tv_sec - from.tv_sec) * 1000 + (to.tv_nsec - from.tv_nsec) / 1000000;
  printf("recv 0 waits for something: %d %s\n", r, ms >= 100 ? "waited" : "at once");
  printf("recv 0, something there: %d\n", (int)recv(c, b, 0, MSG_DONTWAIT));
  printf("it is still there: %d\n", (int)recv(c, b, 8, MSG_DONTWAIT));
  shutdown(other, SHUT_WR); struct pollfd p = { c, POLLIN, 0 }; poll(&p, 1, 2000);
  printf("recv 0 at the end: %d\n", (int)recv(c, b, 0, MSG_DONTWAIT));
  return 0;
}
