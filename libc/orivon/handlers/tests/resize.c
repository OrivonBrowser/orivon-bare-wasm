// A full-screen program: SIGWINCH in every wait it has (read, poll, select, computing, writing), the new size read each time, tty_ioctl(4).
// limit: 90
// flags: -lutil
// covers: f:openpty f:ioctl f:read f:sigaction
#include "t.h"
#include <pty.h>
#include <poll.h>
#include <pthread.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#ifndef ROUNDS
#define ROUNDS 250
#endif
static volatile sig_atomic_t winch, wrong; static volatile unsigned long spin; static int m, s, wake[2]; static volatile int cols = 80; static pthread_t main_;
static void on_winch(int sig) { int e = errno; struct winsize w; if (ioctl(s, TIOCGWINSZ, &w) || w.ws_col < 80) wrong++; winch++; write(wake[1], "w", 1); errno = e; }
static _Atomic int want, done;
static void *resizer(void *a) {
  for (int n = 0;; n++) {
    while (want <= n) usleep(100);
    struct winsize w = {24, 80 + n % 100}; usleep(200); ioctl(m, TIOCSWINSZ, &w); cols = w.ws_col; done = n + 1; pthread_kill(main_, SIGWINCH);
    if (n == ROUNDS * 5 - 1) return 0;
  }
}
int main(void) {
  struct winsize w0 = {24, 80}; openpty(&m, &s, 0, 0, &w0); pipe(wake); main_ = pthread_self();
  every(ITIMER_REAL, 0, 0); on(SIGWINCH, on_winch, SA_RESTART);
  pthread_t t; pthread_create(&t, 0, resizer, 0);
  const char *what[] = {"read of the self-pipe", "poll", "select", "a loop", "writing the screen"};
  for (int kind = 0; kind < 5; kind++) {
    int eintr = 0, right = 0; winch = 0;
    for (int r = 0; r < ROUNDS; r++) {
      int before = winch; char c; errno = 0; want++;
      if (kind == 1) { struct pollfd f = {s, POLLIN, 0}; while (winch == before) { if (poll(&f, 1, 5) < 0 && errno == EINTR) eintr++; } }
      if (kind == 2) { while (winch == before) { fd_set f; FD_ZERO(&f); FD_SET(s, &f); struct timeval tv = {0, 5000}; if (select(s + 1, &f, 0, 0, &tv) < 0 && errno == EINTR) eintr++; } }
      if (kind == 3) while (winch == before) spin++;
      if (kind == 4) { char b[4096]; while (winch == before) { write(s, "\033[1;1Hhello", 11); read(m, b, sizeof b); } }
      if (read(wake[0], &c, 1) == 1 && c == 'w') right++;
      struct winsize w; ioctl(s, TIOCGWINSZ, &w); if (w.ws_col != cols || w.ws_row != 24) wrong++;
    }
    SAY("%s: resized %d told %d wrong %d", what[kind], (int)winch, right, (int)wrong);
  }
  pthread_join(t, 0);
  return 0;
}
