// covers: f:cfgetispeed f:cfgetospeed f:cfsetispeed f:cfsetospeed f:cfsetspeed f:cfmakeraw
#include "common.h"
#include <pty.h>
#include <termios.h>
int main(void) {
  struct termios t; memset(&t, 0, sizeof t);
  speed_t all[] = {B0, B50, B75, B110, B134, B150, B200, B300, B600, B1200, B1800, B2400, B4800, B9600, B19200, B38400, B57600, B115200, B230400, B460800, B921600, B4000000};
  int in = 0, out = 0, both = 0, n = sizeof all / sizeof *all;
  for (int i = 0; i < n; i++) {
    if (cfsetospeed(&t, all[i]) == 0 && cfgetospeed(&t) == all[i]) out++;
    if (cfsetispeed(&t, all[i]) == 0 && (cfgetispeed(&t) == all[i] || all[i] == B0)) in++;
    if (cfsetspeed(&t, all[i]) == 0 && cfgetospeed(&t) == all[i]) both++;
  }
  printf("speeds %d: out %d in %d both %d\n", n, out, in, both);
  R("cfsetospeed bad", cfsetospeed(&t, 0x12345)); R("cfsetispeed bad", cfsetispeed(&t, 0x12345)); R("cfsetspeed bad", cfsetspeed(&t, 0x12345));
  // on a terminal, what was set is what is read
  int m, s; openpty(&m, &s, 0, 0, 0); tcgetattr(s, &t);
  cfsetispeed(&t, B9600); cfsetospeed(&t, B9600); R("tcsetattr", tcsetattr(s, TCSANOW, &t));
  struct termios g; tcgetattr(m, &g); printf("kept %d %d\n", cfgetispeed(&g) == B9600, cfgetospeed(&g) == B9600);
  // cfmakeraw changes exactly what termios(3) says
  memset(&t, 0xff, sizeof t); cfmakeraw(&t);
  printf("iflag %d\n", (t.c_iflag & (IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL | IXON)) == 0);
  printf("oflag %d lflag %d\n", (t.c_oflag & OPOST) == 0, (t.c_lflag & (ECHO | ECHONL | ICANON | ISIG | IEXTEN)) == 0);
  printf("cflag %d min %d time %d\n", (t.c_cflag & CSIZE) == CS8 && !(t.c_cflag & PARENB), t.c_cc[VMIN], t.c_cc[VTIME]);
  return 0;
}
