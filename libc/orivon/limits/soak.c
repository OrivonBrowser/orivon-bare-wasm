// A server that runs for a long time: TCP accept/serve, files, threads, forks, timers; a line of counts each interval.
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <sys/wait.h>
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static struct sockaddr_in at;
static volatile long conns, files, threads, forks, bad;
#define BAD(what) do { bad++; fprintf(stderr, "bad %s at %.0f: %s\n", what, now(), strerror(errno)); } while (0)

static void *serve(void *a) {
  int c = (int)(long)a; char b[4096]; ssize_t n;
  while ((n = read(c, b, sizeof b)) > 0) if (write(c, b, n) != n) break;
  close(c); return 0;
}
static void *accepts(void *a) {
  int s = (int)(long)a; int ep = epoll_create1(0);
  struct epoll_event e = {EPOLLIN, {.fd = s}}; epoll_ctl(ep, EPOLL_CTL_ADD, s, &e);
  for (;;) {
    if (epoll_wait(ep, &e, 1, 1000) < 1) continue;
    int c = accept(s, 0, 0); if (c < 0) { BAD("accept"); continue; }
    pthread_t t; if (pthread_create(&t, 0, serve, (void *)(long)c)) { BAD("server thread"); close(c); continue; }
    pthread_detach(t);
  }
  return 0;
}
static void client(void) {
  int c = socket(AF_INET, SOCK_STREAM, 0); if (c < 0 || connect(c, (void *)&at, sizeof at)) { BAD("connect"); if (c >= 0) close(c); return; }
  static char out[3000], in[3000]; memset(out, 'a' + conns % 26, sizeof out);
  if (write(c, out, sizeof out) != sizeof out) BAD("send");
  size_t got = 0; while (got < sizeof in) { ssize_t n = read(c, in + got, sizeof in - got); if (n <= 0) break; got += n; }
  if (got != sizeof in || memcmp(in, out, got)) { fprintf(stderr, "got %zu\n", got); BAD("echo"); }
  close(c); conns++;
}
static void filework(long i) {
  char p[64]; sprintf(p, "/tmp/soak-%ld", i % 50);
  int f = open(p, O_CREAT | O_RDWR | O_TRUNC, 0600); if (f < 0) { BAD("open"); return; }
  char b[10000]; memset(b, 'x', sizeof b); if (write(f, b, sizeof b) != sizeof b) BAD("write");
  lseek(f, 0, 0); if (read(f, b, sizeof b) != sizeof b) BAD("read"); close(f);
  if (i % 3 == 0) unlink(p);
  files++;
}
static void *nothing(void *a) { return a; }
int main(int argc, char **argv) {
  setvbuf(stdout, 0, _IOLBF, 0);
  double seconds = argc > 1 ? atof(argv[1]) : 60, every = argc > 2 ? atof(argv[2]) : 30;
  signal(SIGPIPE, SIG_IGN);
  int s = socket(AF_INET, SOCK_STREAM, 0); at.sin_family = AF_INET; at.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  socklen_t len = sizeof at; if (bind(s, (void *)&at, sizeof at) || listen(s, 64) || getsockname(s, (void *)&at, &len)) { perror("listen"); return 1; }
  pthread_t a; pthread_create(&a, 0, accepts, (void *)(long)s);
  double start = now(), next = start + every, last = start; long lc = 0, lf = 0, lt = 0, lk = 0;
  for (long i = 0; now() - start < seconds; i++) {
    client();
    filework(i);
    pthread_t t; if (pthread_create(&t, 0, nothing, 0) || pthread_join(t, 0)) BAD("thread"); else threads++;
    if (i % 10 == 0) { pid_t p = fork(); if (p == 0) _exit(3); int st; if (p < 0 || waitpid(p, &st, 0) != p || WEXITSTATUS(st) != 3) BAD("fork"); else forks++; }
    if (now() >= next) {
      double d = now() - last; int fds = 0; for (int f = 0; f < 200; f++) if (fcntl(f, F_GETFD) >= 0) fds++;
      printf("t %.0f conns/s %.1f files/s %.1f threads/s %.1f forks/s %.1f bad %ld fds %d brk %ld\n", now() - start, (conns - lc) / d, (files - lf) / d, (threads - lt) / d, (forks - lk) / d, bad, fds, (long)sbrk(0));
      last = now(); next += every; lc = conns; lf = files; lt = threads; lk = forks;
    }
    usleep(2000);
  }
  printf("done conns %ld bad %ld\n", conns, bad);
  return 0;
}
