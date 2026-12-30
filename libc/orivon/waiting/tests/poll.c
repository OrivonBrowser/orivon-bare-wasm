// covers: f:poll f:ppoll f:select f:pselect
#include "common.h"
#include <poll.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <signal.h>
#include <time.h>

static void one(const char *n, int fd) {
  struct pollfd p = {fd, POLLIN | POLLOUT | POLLPRI | POLLRDHUP | POLLRDNORM | POLLWRNORM | POLLRDBAND, 77};
  int r = poll(&p, 1, 0);
  fd_set rd, wr, ex; FD_ZERO(&rd); FD_ZERO(&wr); FD_ZERO(&ex);
  int s = -2; int a = 0, b = 0, c = 0;
  if (fd >= 0 && fd < FD_SETSIZE) { FD_SET(fd, &rd); FD_SET(fd, &wr); FD_SET(fd, &ex); struct timeval tv = {0, 0}; errno = 0; s = select(fd + 1, &rd, &wr, &ex, &tv); if (s >= 0) a = !!FD_ISSET(fd, &rd), b = !!FD_ISSET(fd, &wr), c = !!FD_ISSET(fd, &ex); }
  printf("%s: poll %d 0x%x, select %d r%d w%d x%d %s\n", n, r, p.revents, s, a, b, c, s == -1 ? en(errno) : "");
}
static int tcp_pair(int *c, int *s) {
  int l = socket(AF_INET, SOCK_STREAM, 0); struct sockaddr_in a = {.sin_family = AF_INET}; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); socklen_t n = sizeof a;
  if (bind(l, (void *)&a, n) || listen(l, 4) || getsockname(l, (void *)&a, &n)) return -1;
  *c = socket(AF_INET, SOCK_STREAM, 0); if (connect(*c, (void *)&a, n)) return -1;
  *s = accept(l, 0, 0); close(l); return 0;
}
int main(void) {
  signal(SIGPIPE, SIG_IGN);
  char buf[4096];
  one("negative fd", -1);
  one("closed fd", 60);
  int f = open("reg", O_CREAT | O_RDWR, 0600); one("empty regular file", f);
  int ro = open("reg", O_RDONLY); one("read-only file", ro);
  int nul = open("/dev/null", O_RDWR); one("/dev/null", nul);
  int zz = open("/dev/zero", O_RDONLY); one("/dev/zero", zz);
  int ur = open("/dev/urandom", O_RDONLY); one("/dev/urandom", ur);
  int p[2]; pipe(p);
  one("pipe read empty", p[0]); one("pipe write empty", p[1]);
  write(p[1], "a", 1); one("pipe read data", p[0]);
  close(p[1]); one("pipe data writer gone", p[0]);
  read(p[0], buf, 4); one("pipe eof", p[0]); close(p[0]);
  pipe(p); close(p[0]); one("pipe reader gone", p[1]); close(p[1]);
  mkfifo("fifo", 0600);
  int fr = open("fifo", O_RDONLY | O_NONBLOCK); one("fifo never written", fr);
  int fw = open("fifo", O_WRONLY); one("fifo writer open", fr);
  close(fw); one("fifo writer gone", fr); close(fr); unlink("fifo");
  int u[2]; socketpair(AF_UNIX, SOCK_STREAM, 0, u);
  one("unix idle", u[0]); shutdown(u[0], SHUT_RD); one("unix shut read", u[0]); shutdown(u[0], SHUT_WR); one("unix shut both", u[0]);
  one("unix peer of that", u[1]);
  close(u[0]); one("unix peer closed", u[1]); close(u[1]);
  int c, s;
  if (tcp_pair(&c, &s) == 0) {
    one("tcp idle", c);
    shutdown(c, SHUT_RD); one("tcp shut read", c);
    shutdown(c, SHUT_WR); usleep(100000); one("tcp after own shutdown", s);
    close(c); close(s);
  } else printf("tcp %s\n", en(errno));

  // several in one call, with an invalid and a negative one
  pipe(p); write(p[1], "a", 1);
  struct pollfd v[5] = {{p[0], POLLIN, 0}, {-5, POLLIN, 9}, {61, POLLIN, 0}, {p[1], POLLIN, 0}, {p[0], POLLIN, 0}};
  R("five", poll(v, 5, 0));
  for (int i = 0; i < 5; i++) printf("  revents 0x%x\n", v[i].revents);
  R("none, timeout 30", poll(NULL, 0, 30));
  struct timespec a, b; clock_gettime(CLOCK_MONOTONIC, &a); poll(NULL, 0, 200); clock_gettime(CLOCK_MONOTONIC, &b);
  long ms = (b.tv_sec - a.tv_sec) * 1000 + (b.tv_nsec - a.tv_nsec) / 1000000; printf("slept at least 199ms: %d, under 5s: %d\n", ms >= 199, ms < 5000);
  struct rlimit lim; getrlimit(RLIMIT_NOFILE, &lim);
  static struct pollfd many[200000]; for (int i = 0; i < 200000; i++) many[i].fd = -1;
  R("nfds at the limit", lim.rlim_cur < 200000 ? poll(many, lim.rlim_cur, 0) : -2);
  // select: errors and its timeout
  fd_set rd; FD_ZERO(&rd); FD_SET(61, &rd); struct timeval tv = {0, 0};
  R("select closed fd", select(62, &rd, 0, 0, &tv));
  R("select nfds -1", select(-1, 0, 0, 0, &tv));
  tv = (struct timeval){-1, 0}; R("select negative timeout", select(0, 0, 0, 0, &tv));
  tv = (struct timeval){0, 2000000}; FD_ZERO(&rd); FD_SET(p[0], &rd); R("select usec over a second", select(p[0] + 1, &rd, 0, 0, &tv));
  printf("time left under 2s: %d, over 1s: %d\n", tv.tv_sec < 2, tv.tv_sec >= 1);
  tv = (struct timeval){0, 50000}; R("select sleeps", select(0, 0, 0, 0, &tv)); printf("left %ld.%06ld\n", (long)tv.tv_sec, (long)tv.tv_usec);
  FD_ZERO(&rd); FD_SET(p[0], &rd); FD_SET(p[1], &rd);
  R("select nfds cuts", select(p[0], &rd, 0, 0, &(struct timeval){0, 0}));
  FD_ZERO(&rd); FD_SET(p[0], &rd); R("select nfds FD_SETSIZE", select(FD_SETSIZE, &rd, 0, 0, &(struct timeval){0, 0}));
  // high descriptor
  int hi = dup2(p[0], 900); if (hi == 900) { one("fd 900", 900); close(900); }
  struct timespec ts = {0, 1000000000}; R("ppoll bad nsec", ppoll(v, 1, &ts, 0));
  ts = (struct timespec){-1, 0}; R("ppoll negative", ppoll(v, 1, &ts, 0));
  R("pselect bad nsec", pselect(0, 0, 0, 0, &(struct timespec){0, 1000000000}, 0));
  ts = (struct timespec){0, 30000000}; R("ppoll sleeps", ppoll(0, 0, &ts, 0)); printf("ts unchanged %d\n", ts.tv_nsec == 30000000);
  R("pselect sleeps", pselect(0, 0, 0, 0, &ts, 0)); printf("ts unchanged %d\n", ts.tv_nsec == 30000000);
  R("ppoll ready", ppoll(v, 1, NULL, 0));
  close(f); unlink("reg");
  return 0;
}
