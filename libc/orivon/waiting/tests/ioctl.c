// covers: o:FIONBIO o:FIONREAD o:TIOCINQ o:FIOCLEX o:FIONCLEX o:SIOCGPGRP
#include "common.h"
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <linux/sockios.h>
#include <sys/eventfd.h>
#include <pty.h>
#include <poll.h>
#include <signal.h>

static void count(const char *n, int fd) { int v = -7; errno = 0; int r = ioctl(fd, FIONREAD, &v); printf("%s: %d %s %d\n", n, r, en(r ? errno : 0), r ? -1 : v); }
static void flags(const char *n, int fd) {
  int on = 1, off = 0, a, b, c, d;
  errno = 0; a = ioctl(fd, FIONBIO, &on); b = !!(fcntl(fd, F_GETFL) & O_NONBLOCK); ioctl(fd, FIONBIO, &off); c = !!(fcntl(fd, F_GETFL) & O_NONBLOCK);
  d = ioctl(fd, FIOCLEX); int e = fcntl(fd, F_GETFD) & 1; int f = ioctl(fd, FIONCLEX); int g = fcntl(fd, F_GETFD) & 1;
  printf("%s: nbio %d %d %d, clex %d %d %d %d\n", n, a, b, c, d, e, f, g);
}
static volatile sig_atomic_t io;
static void h(int s) { io++; }
int main(void) {
  int fd = open("reg", O_CREAT | O_RDWR | O_TRUNC, 0600); write(fd, "0123456789", 10); lseek(fd, 3, SEEK_SET);
  count("file at 3", fd);
  flags("file", fd);
  int p[2]; pipe(p); count("pipe empty", p[0]); write(p[1], "abcd", 4); count("pipe", p[0]); count("pipe write end", p[1]); flags("pipe", p[0]);
  int u[2]; socketpair(AF_UNIX, SOCK_STREAM, 0, u); count("unix empty", u[0]); write(u[1], "abc", 3); write(u[1], "de", 2); count("unix", u[0]); flags("unix", u[0]);
  int dg[2]; socketpair(AF_UNIX, SOCK_DGRAM, 0, dg); write(dg[1], "abc", 3); write(dg[1], "de", 2); count("unix dgram first", dg[0]);
  int l = socket(AF_INET, SOCK_STREAM, 0); struct sockaddr_in a = {.sin_family = AF_INET}; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); socklen_t n = sizeof a;
  bind(l, (void *)&a, n); listen(l, 4); getsockname(l, (void *)&a, &n);
  int c = socket(AF_INET, SOCK_STREAM, 0); connect(c, (void *)&a, n); int s = accept(l, 0, 0);
  count("tcp idle", c); send(s, "hello", 5, 0); usleep(100000); count("tcp data", c); flags("tcp", c);
  int ud = socket(AF_INET, SOCK_DGRAM, 0); struct sockaddr_in ua = a; ua.sin_port = 0; bind(ud, (void *)&ua, sizeof ua); n = sizeof ua; getsockname(ud, (void *)&ua, &n);
  int uc = socket(AF_INET, SOCK_DGRAM, 0); count("udp empty", ud); sendto(uc, "1234567", 7, 0, (void *)&ua, n); sendto(uc, "12", 2, 0, (void *)&ua, n); usleep(100000); count("udp first datagram", ud); flags("udp", ud);
  int ev = eventfd(1, 0); count("eventfd", ev); flags("eventfd", ev);
  int m, sl; openpty(&m, &sl, 0, 0, 0); count("tty empty", sl); write(m, "ab\ncd", 5); usleep(50000); count("tty canonical", sl); count("master has echo", m); flags("tty", sl); flags("master", m);
  int nul = open("/dev/null", O_RDWR); count("/dev/null", nul);
  count("closed", 300);
  int on = 1;
  R("FIONBIO closed", ioctl(300, FIONBIO, &on)); R("FIOCLEX closed", ioctl(300, FIOCLEX)); R("FIONCLEX closed", ioctl(300, FIONCLEX));
  R("FIONREAD bad pointer", ioctl(p[0], FIONREAD, (void *)-64)); R("FIONBIO bad pointer", ioctl(p[0], FIONBIO, (void *)-64));
  // nonblocking by ioctl is the same flag a dup sees
  int q[2]; pipe(q); int d = dup(q[0]); ioctl(q[0], FIONBIO, &on); char b[4]; R("dup read", read(d, b, 1));
  // SIOCGPGRP / SIOCSPGRP and FIOASYNC's owner on a socket
  int own = -9; R("SIOCGPGRP fresh socket", ioctl(c, SIOCGPGRP, &own)); printf("owner %d\n", own);
  own = getpid(); R("SIOCSPGRP", ioctl(c, SIOCSPGRP, &own)); own = 0; R("SIOCGPGRP", ioctl(c, SIOCGPGRP, &own)); printf("owner is me %d, fcntl %d\n", own == getpid(), fcntl(c, F_GETOWN) == getpid());
  R("SIOCGPGRP on file", ioctl(fd, SIOCGPGRP, &own));
  R("SIOCGPGRP on pipe", ioctl(p[0], SIOCGPGRP, &own));
  unlink("reg");
  return 0;
}
