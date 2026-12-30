// covers: f:tcdrain f:tcflow f:tcflush f:tcsendbreak o:FIONREAD o:TIOCINQ o:FIONBIO
#include "common.h"
#include <pty.h>
#include <termios.h>
#include <poll.h>
#include <sys/ioctl.h>
static int m, s;
static int waiting(int fd) { int n = -1; ioctl(fd, FIONREAD, &n); return n; }
int main(void) {
  openpty(&m, &s, 0, 0, 0);
  struct termios t; tcgetattr(s, &t); cfmakeraw(&t); tcsetattr(s, TCSANOW, &t);
  R("tcdrain", tcdrain(s)); R("tcdrain master", tcdrain(m));
  R("tcflow OOFF", tcflow(s, TCOOFF)); R("tcflow OON", tcflow(s, TCOON));
  R("tcflow IOFF", tcflow(s, TCIOFF)); R("tcflow ION", tcflow(s, TCION));
  char b[64]; fcntl(m, F_SETFL, O_NONBLOCK); while (read(m, b, sizeof b) > 0) {}
  R("tcflush IFLUSH", tcflush(s, TCIFLUSH)); R("tcflush OFLUSH", tcflush(s, TCOFLUSH)); R("tcflush IOFLUSH", tcflush(s, TCIOFLUSH));
  R("tcsendbreak 0", tcsendbreak(s, 0)); R("tcsendbreak 1", tcsendbreak(s, 1));
  R("tcflow bad", tcflow(s, 99)); R("tcflush bad", tcflush(s, 99));
  int fd = open("reg", O_CREAT | O_RDWR, 0600);
  R("tcdrain file", tcdrain(fd)); R("tcflow file", tcflow(fd, TCOON)); R("tcflush file", tcflush(fd, TCIFLUSH)); R("tcsendbreak file", tcsendbreak(fd, 0));
  R("tcdrain -1", tcdrain(-1)); R("tcflow -1", tcflow(-1, TCOON)); R("tcflush -1", tcflush(-1, TCIFLUSH)); R("tcsendbreak -1", tcsendbreak(-1, 0));
  // flush: what Linux drops
  write(m, "typed", 5); usleep(30000); printf("waiting %d\n", waiting(s)); tcflush(s, TCIFLUSH); printf("after IFLUSH %d\n", waiting(s));
  write(s, "shown", 5); usleep(30000); printf("output %d\n", waiting(m)); tcflush(s, TCOFLUSH);
  while (read(m, b, sizeof b) > 0) {}
  // flow: output stopped
  struct pollfd p = {m, POLLIN, 0};
  tcflow(s, TCOOFF); int f = fcntl(s, F_GETFL); fcntl(s, F_SETFL, f | O_NONBLOCK); errno = 0; int r = write(s, "held", 4); printf("write while off: %d %s\n", r, en(r < 0 ? errno : 0)); printf("master sees it %d\n", poll(&p, 1, 50));
  tcflow(s, TCOON); usleep(30000); printf("after on %d\n", poll(&p, 1, 50));
  // TIOCSTOP by the keyboard: ^S holds the output, ^Q lets it go
  while (read(m, b, sizeof b) > 0) {}
  tcgetattr(s, &t); t.c_iflag |= IXON; tcsetattr(s, TCSANOW, &t);
  write(m, "\x13", 1); usleep(30000); errno = 0; r = write(s, "held", 4); printf("write after ^S: %d %s\n", r, en(r < 0 ? errno : 0)); printf("master sees it %d\n", poll(&p, 1, 50));
  write(m, "\x11", 1); usleep(30000); printf("after ^Q %d\n", poll(&p, 1, 50));
  return 0;
}
