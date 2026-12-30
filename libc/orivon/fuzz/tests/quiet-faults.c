// covers: f:openpty f:waitid f:socketpair f:shutdown f:poll f:ioctl
// build: fork
// What a new terminal's size is, how it shows a newline typed as it is, what a wait for stops says of a child that has ended,
// and what a socket pair shut both ways tells poll and FIONREAD.
#define _GNU_SOURCE
#include <errno.h>
#include <poll.h>
#include <pty.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/wait.h>

int main(void) {
  int m, s;
  if (openpty(&m, &s, 0, 0, 0)) return 1;
  struct winsize w;
  ioctl(s, TIOCGWINSZ, &w);
  printf("new terminal: %dx%d\n", w.ws_row, w.ws_col);
  /* ^V, a newline, then the newline that ends the line. */
  write(m, "\x16\n\n", 3);
  struct pollfd p = { s, POLLIN, 0 };
  poll(&p, 1, 1000);
  char b[64];
  long n = read(s, b, sizeof b);
  printf("read %ld bytes\n", n);
  usleep(100000);
  n = read(m, b, sizeof b);
  printf("echo:");
  for (long i = 0; i < n; i++) printf(" %02x", b[i]);
  printf("\n");

  pid_t child = fork();
  if (!child) _exit(7);
  siginfo_t si;
  waitid(P_PID, child, &si, WEXITED | WNOWAIT);
  errno = 0;
  int r = waitid(P_PID, child, &si, WSTOPPED | WNOHANG);
  printf("wait for a stop of an ended child: %d %s\n", r, !r ? "" : errno == ECHILD ? "ECHILD" : "other errno");
  errno = 0;
  r = waitid(P_ALL, 0, &si, WCONTINUED | WNOHANG);
  printf("wait for any going on: %d %s\n", r, !r ? "" : errno == ECHILD ? "ECHILD" : "other errno");
  waitpid(child, 0, 0);

  int types[] = { SOCK_STREAM, SOCK_DGRAM, SOCK_SEQPACKET };
  const char *names[] = { "stream", "datagram", "seqpacket" };
  for (int i = 0; i < 3; i++) {
    int f[2], q = -1;
    socketpair(AF_UNIX, types[i], 0, f);
    send(f[0], "abc", 3, 0);
    send(f[0], "defg", 4, 0);
    ioctl(f[1], FIONREAD, &q);
    printf("%s: %d waiting\n", names[i], q);
    shutdown(f[1], SHUT_RDWR);
    struct pollfd h = { f[1], POLLIN | POLLOUT | POLLRDHUP, 0 };
    poll(&h, 1, 0);
    printf("%s shut both ways: hang-up %d, end of input %d\n", names[i], !!(h.revents & POLLHUP), !!(h.revents & POLLRDHUP));
  }
  return 0;
}
