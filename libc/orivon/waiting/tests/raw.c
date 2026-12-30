// covers: f:tcsetattr f:cfmakeraw
#include "common.h"
#include <pty.h>
#include <termios.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <time.h>
#include <sys/ioctl.h>
#include <sys/epoll.h>

static int m, s;
static long ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000 + t.tv_nsec / 1000000; }
static void set(int min, int time) { struct termios t; tcgetattr(s, &t); cfmakeraw(&t); t.c_cc[VMIN] = min; t.c_cc[VTIME] = time; tcsetattr(s, TCSAFLUSH, &t); }
struct w { int delay_ms; const char *what; };
static void *later(void *x) { struct w *w = x; usleep(w->delay_ms * 1000); write(m, w->what, strlen(w->what)); return 0; }
static void *two(void *x) { usleep(150000); write(m, "ab", 2); usleep(150000); write(m, "cd", 2); return 0; }
static void rd(const char *n, int size, int lo, int hi) {
  char b[64]; long a = ms(); errno = 0; int r = read(s, b, size); long d = ms() - a;
  printf("%s: %d%s%s [%.*s] in time %d\n", n, r, r < 0 ? " " : "", r < 0 ? en(errno) : "", r > 0 ? r : 0, b, d >= lo && d < hi);
}
int main(void) {
  openpty(&m, &s, 0, 0, 0);
  pthread_t t;
  set(0, 0); rd("min0 time0 empty", 10, 0, 100); write(m, "abc", 3); usleep(50000); rd("min0 time0 data", 10, 0, 100);
  set(0, 3); rd("min0 time3 empty", 10, 250, 2000);
  struct w w = {100, "z"}; pthread_create(&t, 0, later, &w); rd("min0 time3 data comes", 10, 50, 280); pthread_join(t, 0);
  set(3, 0); pthread_create(&t, 0, two, 0); rd("min3 time0", 10, 200, 3000); pthread_join(t, 0);
  set(3, 0); write(m, "ab", 2); struct pollfd p = {s, POLLIN, 0}; usleep(30000); printf("poll with 2 of min 3: %d\n", poll(&p, 1, 30));
  write(m, "c", 1); usleep(30000); printf("poll with 3 of min 3: %d\n", poll(&p, 1, 30)); rd("then read", 10, 0, 100);
  set(5, 0); write(m, "ab", 2); usleep(30000); rd("min5 asks 2", 2, 0, 100);
  set(5, 3); write(m, "ab", 2); rd("min5 time3 two bytes then silence", 10, 250, 2000);
  set(5, 3); w = (struct w){600, "q"}; pthread_create(&t, 0, later, &w); rd("min5 time3 timer starts at first byte", 10, 800, 3000); pthread_join(t, 0);
  set(5, 3); write(m, "abcde", 5); usleep(30000); rd("min5 time3 all there", 10, 0, 100);
  set(3, 0); fcntl(s, F_SETFL, O_NONBLOCK); rd("nonblock min3 empty", 10, 0, 100); write(m, "a", 1); usleep(30000); rd("nonblock min3 one byte", 10, 0, 100); fcntl(s, F_SETFL, 0);
  // FIONREAD, and what tcsetattr's three actions do to what is waiting
  set(1, 0); int n = -1; write(m, "hello", 5); usleep(30000);
  R("FIONREAD", ioctl(s, FIONREAD, &n)); printf("n %d\n", n);
  R("TIOCINQ", ioctl(s, TIOCINQ, &n)); printf("n %d\n", n);
  struct termios c; tcgetattr(s, &c); R("TCSANOW", tcsetattr(s, TCSANOW, &c)); ioctl(s, FIONREAD, &n); printf("waiting %d\n", n);
  R("TCSADRAIN", tcsetattr(s, TCSADRAIN, &c)); ioctl(s, FIONREAD, &n); printf("waiting %d\n", n);
  R("TCSAFLUSH", tcsetattr(s, TCSAFLUSH, &c)); ioctl(s, FIONREAD, &n); printf("waiting %d\n", n);
  R("bad action", tcsetattr(s, 9, &c));
  R("TCSADRAIN on master", tcsetattr(m, TCSADRAIN, &c));
  // from canonical to raw: what was half typed can be read
  tcgetattr(s, &c); c.c_lflag |= ICANON; c.c_lflag &= ~ECHO; tcsetattr(s, TCSANOW, &c); write(m, "half", 4); usleep(30000);
  printf("canonical half line readable: %d\n", poll(&p, 1, 30)); ioctl(s, FIONREAD, &n); printf("FIONREAD %d\n", n);
  c.c_lflag &= ~ICANON; tcsetattr(s, TCSANOW, &c); printf("raw now: %d\n", poll(&p, 1, 100)); rd("read", 10, 0, 100);
  // epoll on the slave, and the master's end
  int ep = epoll_create1(0); struct epoll_event e = {EPOLLIN, {.fd = 1}}, o; R("epoll add tty", epoll_ctl(ep, EPOLL_CTL_ADD, s, &e));
  R("epoll idle", epoll_wait(ep, &o, 1, 0)); write(m, "k", 1); R("epoll ready", epoll_wait(ep, &o, 1, 500)); rd("read", 10, 0, 100);
  return 0;
}
