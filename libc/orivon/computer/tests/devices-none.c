// linux: no, a machine has USB and serial devices, which the table says a program here cannot reach
// Reaching a USB or serial device directly fails with an ordinary errno.
// covers: l:23 l:24
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <termios.h>
#include <unistd.h>

int main(void) {
  const char *dev[] = {"/dev/bus/usb/001/001", "/dev/usb/lp0", "/dev/hidraw0", "/dev/ttyUSB0", "/dev/ttyACM0", "/dev/ttyS0", "/dev/serial/by-id/x"};
  for (int i = 0; i < 7; i++) { errno = 0; int fd = open(dev[i], O_RDWR | O_NOCTTY | O_NONBLOCK); printf("%s %d %s\n", dev[i], fd < 0 ? -1 : 0, errno == ENOENT ? "ENOENT" : strerror(errno)); }
  const char *dirs[] = {"/dev/bus/usb", "/sys/bus/usb/devices", "/dev/serial", "/sys/class/tty"};
  for (int i = 0; i < 4; i++) { DIR *d = opendir(dirs[i]); int n = 0; struct dirent *e; while (d && (e = readdir(d))) n += e->d_name[0] != '.'; if (d) closedir(d); printf("%s devices %d\n", dirs[i], n); }
  struct termios t; printf("tcgetattr on a bad device %d\n", tcgetattr(-1, &t));
  errno = 0; int s = socket(31 /* bluetooth */, SOCK_RAW, 0); printf("bluetooth socket %d %d\n", s < 0 ? -1 : 0, errno == EAFNOSUPPORT || errno == EPROTONOSUPPORT || errno == EPERM);
  return 0;
}
