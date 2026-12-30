// covers: f:poll f:openpty
// Corners of terminals and of polling: the byte 0xff under PARMRK, a socket that was never connected, a directory and a
// terminal made with no size.
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <pty.h>
#include <stdio.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <termios.h>
#include <unistd.h>

static void show(const char *label, int fd, int asked) {
  struct pollfd one = { fd, asked, 0 };
  int got = poll(&one, 1, 300);
  printf("%s: %d%s%s%s%s%s\n", label, got, one.revents & POLLIN ? " IN" : "", one.revents & POLLOUT ? " OUT" : "",
         one.revents & POLLPRI ? " PRI" : "", one.revents & POLLHUP ? " HUP" : "", one.revents & POLLERR ? " ERR" : "");
}

int main(void) {
  int master, slave;
  struct winsize size;
  if (openpty(&master, &slave, 0, 0, 0)) return 1;
  memset(&size, 9, sizeof size);
  ioctl(slave, TIOCGWINSZ, &size);
  printf("a terminal made with no size: %d x %d, %d x %d\n", size.ws_row, size.ws_col, size.ws_xpixel, size.ws_ypixel);

  struct termios t;
  tcgetattr(slave, &t);
  t.c_lflag &= ~(ICANON | ECHO);
  t.c_iflag |= PARMRK | INPCK;
  t.c_iflag &= ~(ISTRIP | IGNPAR);
  t.c_cc[VMIN] = 1;
  t.c_cc[VTIME] = 0;
  tcsetattr(slave, TCSANOW, &t);
  unsigned char in[4] = { 'a', 0xff, 'b', 0 }, out[16];
  write(master, in, 3);
  usleep(100000);
  int got = read(slave, out, sizeof out);
  printf("PARMRK:");
  for (int i = 0; i < got; i++) printf(" %02x", out[i]);
  printf("\n");
  t.c_iflag |= ISTRIP;
  tcsetattr(slave, TCSANOW, &t);
  write(master, in, 3);
  usleep(100000);
  got = read(slave, out, sizeof out);
  printf("PARMRK with ISTRIP:");
  for (int i = 0; i < got; i++) printf(" %02x", out[i]);
  printf("\n");

  int directory = open(".", O_RDONLY | O_DIRECTORY);
  show("a directory", directory, POLLIN | POLLOUT);
  fd_set r, w, x;
  FD_ZERO(&r);
  FD_ZERO(&w);
  FD_ZERO(&x);
  FD_SET(directory, &r), FD_SET(directory, &w), FD_SET(directory, &x);
  struct timeval none = { 0, 0 };
  int ready = select(directory + 1, &r, &w, &x, &none);
  printf("select of a directory: %d %d %d %d\n", ready, !!FD_ISSET(directory, &r), !!FD_ISSET(directory, &w), !!FD_ISSET(directory, &x));

  int fresh = socket(AF_INET, SOCK_STREAM, 0);
  show("a TCP socket never connected", fresh, POLLIN | POLLOUT);
  int udp = socket(AF_INET, SOCK_DGRAM, 0);
  show("a UDP socket never connected", udp, POLLIN | POLLOUT);

  struct sockaddr_in at = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
  socklen_t length = sizeof at;
  int listener = socket(AF_INET, SOCK_STREAM, 0);
  show("a socket bound and not listening", listener, POLLIN | POLLOUT);
  bind(listener, (void *)&at, sizeof at);
  listen(listener, 1);
  show("a listener with nobody waiting", listener, POLLIN | POLLOUT);
  getsockname(listener, (void *)&at, &length);
  return 0;
}
