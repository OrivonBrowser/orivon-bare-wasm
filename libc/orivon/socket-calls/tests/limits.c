// covers: f:socket f:socketpair f:accept f:listen w:sock_open w:sock_pair
// build: fork
#include "t.h"
#include <sys/resource.h>
#include <sys/wait.h>

static void *writer(void *x) {
  int fd = *(int *)x;
  static unsigned char chunk[70000];
  unsigned long at = 0, total = 32UL << 20, sizes[] = {1, 7, 4096, 65536, 69999, 100};
  for (int i = 0; at < total; i++) {
    size_t n = sizes[i % 6];
    if (n > total - at) n = total - at;
    for (size_t k = 0; k < n; k++) chunk[k] = (unsigned char)((at + k) * 2654435761u >> 13);
    ssize_t w = send(fd, chunk, n, 0);
    if (w < 0) { printf("send: %s\n", en(errno)); break; }
    at += w;
  }
  shutdown(fd, SHUT_WR);
  return 0;
}
static void bulk(const char *label, int a, int b, size_t readsize, int slow) {
  pthread_t th;
  pthread_create(&th, 0, writer, &a);
  static unsigned char buf[1 << 20];
  unsigned long at = 0, bad = 0;
  ssize_t n;
  for (int i = 0; (n = recv(b, buf, readsize, 0)) > 0; i++) {
    for (ssize_t k = 0; k < n; k++) bad += buf[k] != (unsigned char)((at + k) * 2654435761u >> 13);
    at += n;
    if (slow && i % 256 == 0) msleep(2);
  }
  pthread_join(th, 0);
  printf("%s: %lu bytes, %lu wrong, end %ld\n", label, at, bad, (long)n);
  close(a); close(b);
}

int main(void) {
  signal(SIGPIPE, SIG_IGN);
  setvbuf(stdout, 0, _IOLBF, 0);
  int c, s, sp[2];
  tcp_pair(&c, &s); bulk("tcp big reads", c, s, 1 << 20, 0);
  tcp_pair(&c, &s); bulk("tcp 3000 byte reads, slow", c, s, 3000, 1);
  tcp_pair(&c, &s); bulk("tcp back", s, c, 65536, 0);
  socketpair(AF_UNIX, SOCK_STREAM, 0, sp); bulk("unix stream", sp[0], sp[1], 8191, 0);

  /* both directions at once between two processes */
  tcp_pair(&c, &s);
  fflush(stdout);
  if (fork() == 0) {
    close(c);
    char b[10000];
    ssize_t n;
    while ((n = recv(s, b, sizeof b, 0)) > 0) for (ssize_t done = 0; done < n;) { ssize_t w = send(s, b + done, n - done, 0); if (w < 0) _exit(2); done += w; }
    _exit(n < 0);
  }
  close(s);
  {
    pthread_t th;
    pthread_create(&th, 0, writer, &c);
    static unsigned char buf[1 << 16];
    unsigned long at = 0, bad = 0;
    ssize_t n;
    while ((n = recv(c, buf, sizeof buf, 0)) > 0) { for (ssize_t k = 0; k < n; k++) bad += buf[k] != (unsigned char)((at + k) * 2654435761u >> 13); at += n; }
    pthread_join(th, 0);
    int st = -1;
    wait(&st);
    printf("echoed by a child: %lu bytes, %lu wrong, child %d\n", at, bad, st);
    close(c);
  }

  /* a backlog of 1 with more callers than room: all get in once accepted */
  int port, l = listener(&port, 1);
  struct sockaddr_in a = lo4(port);
  int callers[6], up = 0;
  for (int i = 0; i < 6; i++) { callers[i] = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0); connect(callers[i], SA(&a), sizeof a); }
  msleep(300);
  int got = 0;
  fcntl(l, F_SETFL, O_NONBLOCK);
  for (long end = now_ms() + 3000; got < 6 && now_ms() < end;) { int x = accept(l, 0, 0); if (x >= 0) { got++; close(x); } else msleep(50); }
  for (int i = 0; i < 6; i++) { struct pollfd p = {callers[i], POLLOUT, 0}; if (poll(&p, 1, 1000) > 0 && geti(callers[i], SOL_SOCKET, SO_ERROR) == 0) up++; close(callers[i]); }
  printf("backlog 1: two or more accepted %d, two or more connected %d\n", got >= 2, up >= 2);
  close(l);

  /* descriptors run out, and come back */
  struct rlimit r;
  getrlimit(RLIMIT_NOFILE, &r);
  struct rlimit small = {40, r.rlim_max};
  R("lower the limit", setrlimit(RLIMIT_NOFILE, &small));
  l = listener(&port, 4);
  a = lo4(port);
  c = socket(AF_INET, SOCK_STREAM, 0);
  connect(c, SA(&a), sizeof a);
  int fds[64], n = 0;
  while (n < 64 && (fds[n] = socket(AF_INET, SOCK_DGRAM, 0)) >= 0) n++;
  printf("socket at the limit: %s, last fd %d\n", en(errno), n ? fds[n - 1] : -1);
  R("socketpair", socketpair(AF_UNIX, SOCK_STREAM, 0, sp));
  R("unix socket", socket(AF_UNIX, SOCK_STREAM, 0));
  R("accept", accept(l, 0, 0));
  close(fds[--n]);
  R("socketpair with one free", socketpair(AF_UNIX, SOCK_STREAM, 0, sp));
  OK("accept with one free", accept(l, 0, 0));
  for (int i = 0; i < n; i++) close(fds[i]);
  setrlimit(RLIMIT_NOFILE, &r);
  close(c); close(l);

  /* many sockets, again and again */
  int failed = 0;
  for (int i = 0; i < 600; i++) {
    int x, y;
    int lp, ls = listener(&lp, 1);
    struct sockaddr_in to = lo4(lp);
    x = socket(AF_INET, SOCK_STREAM, 0);
    if (connect(x, SA(&to), sizeof to)) failed++;
    y = accept(ls, 0, 0);
    if (y < 0) failed++;
    close(x); close(y); close(ls);
  }
  printf("600 connections one after another: %d failed\n", failed);
  int held[200], k = 0;
  while (k < 200) { held[k] = socket(AF_INET, SOCK_DGRAM, 0); struct sockaddr_in z = lo4(0); if (held[k] < 0 || bind(held[k], SA(&z), sizeof z)) break; k++; }
  printf("200 bound udp sockets at once: %d%s\n", k, k < 200 ? en(errno) : "");
  for (int i = 0; i < k; i++) close(held[i]);
  return 0;
}
