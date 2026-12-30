// What a program sees of the terminal a page holds for it: driven by drive.py on Linux and drive.mjs in a tab, with the same steps.
#include "../tests/common.h"
#include <termios.h>
#include <signal.h>
#include <poll.h>
#include <sys/ioctl.h>

static volatile sig_atomic_t ni, nz, nw;
static void h(int s) { if (s == SIGINT) ni++; else if (s == SIGTSTP) nz++; else nw++; }
static void until(volatile sig_atomic_t *v, int n) { for (int i = 0; i < 300 && *v < n; i++) usleep(10000); }

int main(int argc, char **argv) {
  if (argc > 1) { // no handler: Ctrl-C ends it
    printf("ready-default\n"); char c; while (read(0, &c, 1) == 1) {} printf("read ended\n"); return 7; }
  struct winsize w; ioctl(0, TIOCGWINSZ, &w);
  printf("tty %d %d %d size %d %d\n", isatty(0), isatty(1), isatty(2), w.ws_row, w.ws_col);
  struct sigaction sa = {.sa_handler = h}; sigaction(SIGINT, &sa, 0); sigaction(SIGTSTP, &sa, 0); sigaction(SIGWINCH, &sa, 0);
  struct termios cooked, raw; tcgetattr(0, &cooked); raw = cooked; cfmakeraw(&raw); tcsetattr(0, TCSANOW, &raw);
  printf("ready-paste\r\n");
  // 100 KB at once
  static char b[1 << 17]; long n = 0; unsigned sum = 0, reads = 0;
  while (n < 102400) { int r = read(0, b, sizeof b); if (r <= 0) break; for (int i = 0; i < r; i++) sum = sum * 31 + (unsigned char)b[i]; n += r; reads++; }
  printf("paste %ld sum %u\r\n", n, sum);
  // one character cut in three writes
  printf("ready-utf8\r\n");
  n = 0; while (n < 4) { int r = read(0, b + n, 16); if (r <= 0) break; n += r; }
  printf("utf8 %ld %02x %02x %02x %02x\r\n", n, (unsigned char)b[0], (unsigned char)b[1], (unsigned char)b[2], (unsigned char)b[3]);
  tcsetattr(0, TCSANOW, &cooked);
  // a pasted text in canonical mode, many lines
  printf("ready-lines\n");
  long lines = 0, bytes = 0; while (lines < 1000) { int r = read(0, b, sizeof b); if (r <= 0) break; bytes += r; for (int i = 0; i < r; i++) lines += b[i] == '\n'; }
  printf("lines %ld bytes %ld\n", lines, bytes);
  printf("ready-resize\n");
  until(&nw, 1); ioctl(0, TIOCGWINSZ, &w); printf("winch %d size %d %d\n", nw > 0, w.ws_row, w.ws_col);
  printf("ready-intr\n"); until(&ni, 1); printf("int %d\n", (int)ni);
  printf("ready-susp\n"); until(&nz, 1); printf("tstp %d\n", (int)nz);
  // erase of a two-byte character, as the terminal edits it
  printf("ready-erase\n"); int r = read(0, b, 64); printf("line %d:", r); for (int i = 0; i < r; i++) printf(" %02x", (unsigned char)b[i]); printf("\n");
  printf("ready-eof\n"); r = read(0, b, 64); printf("eof read %d\n", r);
  return 0;
}
