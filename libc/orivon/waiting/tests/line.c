// build: fork
// covers: f:tcsetattr f:tcgetattr f:openpty
#include "common.h"
#include <pty.h>
#include <termios.h>
#include <sys/ioctl.h>
#include <poll.h>
#include <signal.h>
#include <sys/wait.h>

static int m, s;
static struct termios base;
static void esc(const char *s_, int n) { for (int i = 0; i < n; i++) { unsigned char c = s_[i]; if (c == '\n') printf("\\n"); else if (c == '\r') printf("\\r"); else if (c < 32 || c >= 127) printf("\\x%02x", c); else putchar(c); } }
static int readn(int fd, char *b, int max) { int n = 0; struct pollfd p = {fd, POLLIN, 0}; while (n < max && poll(&p, 1, 60) == 1 && (p.revents & POLLIN)) { int r = read(fd, b + n, max - n); if (r <= 0) break; n += r; } return n; }
static void open_(struct termios *t) { if (openpty(&m, &s, 0, 0, 0)) { printf("openpty %s\n", en(errno)); exit(1); } tcgetattr(s, &base); if (t) *t = base; }
static void shut(void) { close(m); close(s); }
// Types `in` at the master; prints what each read of the slave gives, one by one, and what the master shows.
static void feed(const char *label, struct termios *t, const char *in, int len) {
  if (tcsetattr(s, TCSANOW, t)) printf("tcsetattr %s\n", en(errno));
  write(m, in, len < 0 ? strlen(in) : len); usleep(30000);
  printf("%s: in", label);
  struct pollfd p = {s, POLLIN, 0}; char b[256];
  for (int k = 0; k < 8 && poll(&p, 1, 60) == 1; k++) { int r = read(s, b, sizeof b); if (r < 0) { printf(" %s", en(errno)); break; } printf(" ["); esc(b, r); printf("]"); }
  int r = readn(m, b, sizeof b); printf(" echo ["); esc(b, r); printf("]\n");
  tcflush(s, TCIOFLUSH);
}
// Writes `out` at the slave and prints what the master reads.
static void out(const char *label, struct termios *t, const char *o) {
  tcsetattr(s, TCSANOW, t); write(s, o, strlen(o)); usleep(20000);
  char b[256]; int r = readn(m, b, sizeof b); printf("%s: [", label); esc(b, r); printf("]\n");
}
#define CASE(label, change, input) do { open_(&t); change; feed(label, &t, input, -1); shut(); } while (0)
#define OUT(label, change, output) do { open_(&t); change; out(label, &t, output); shut(); } while (0)
static volatile sig_atomic_t ni, nq, ns;
static void hh(int sig) { if (sig == SIGINT) ni++; else if (sig == SIGQUIT) nq++; else ns++; }

int main(void) {
  struct termios t;
  // input flags
  CASE("default", , "ab\r");
  CASE("-icrnl", t.c_iflag &= ~ICRNL, "ab\rc\n");
  CASE("inlcr", (t.c_iflag |= INLCR, t.c_iflag &= ~ICRNL, t.c_lflag &= ~ICANON), "a\nb");
  CASE("igncr", t.c_iflag |= IGNCR, "a\rb\n");
  CASE("istrip", t.c_iflag |= ISTRIP, "\xe1\xe2\n");
  CASE("no istrip", , "\xe1\xe2\n");
  CASE("iuclc", t.c_iflag |= IUCLC, "ABc\n");
  CASE("iuclc no iexten", (t.c_iflag |= IUCLC, t.c_lflag &= ~IEXTEN), "ABc\n");
  CASE("ixon", , "a\x13\x11" "b\n");
  CASE("-ixon", t.c_iflag &= ~IXON, "a\x13\x11" "b\n");
  CASE("imaxbel plain", t.c_iflag |= IMAXBEL, "x\n");
  // output flags
  OUT("opost onlcr", , "a\nb");
  OUT("-opost", t.c_oflag &= ~OPOST, "a\nb\r");
  OUT("-onlcr", t.c_oflag &= ~ONLCR, "a\nb");
  OUT("ocrnl", t.c_oflag |= OCRNL, "a\rb");
  OUT("olcuc", t.c_oflag |= OLCUC, "aBz9");
  OUT("onocr", t.c_oflag |= ONOCR, "\rab\r\r");
  OUT("onlret", (t.c_oflag |= ONLRET | ONOCR, t.c_oflag &= ~ONLCR), "ab\n\rc");
  OUT("tab3", t.c_oflag |= TAB3, "a\tb\t.");
  OUT("tab0", , "a\tb");
  // canonical editing
  CASE("erase", , "abc\x7f" "d\n");
  CASE("erase empty", , "\x7f\x7f" "a\n");
  CASE("werase", , "one two  \x17" "x\n");
  CASE("kill", , "abc\x15" "z\n");
  CASE("reprint", , "abc\x12\n");
  CASE("lnext", , "a\x16\x7f" "b\n");
  CASE("lnext intr", , "\x16\x03\n");
  CASE("-iexten", t.c_lflag &= ~IEXTEN, "a b\x17\x16\n");
  CASE("eof after text", , "abc\x04");
  CASE("eof alone", , "\x04");
  CASE("two lines", , "a\nb\n");
  CASE("eol", t.c_cc[VEOL] = ';', "a;b;");
  CASE("eol2", t.c_cc[VEOL2] = '|', "a|b");
  CASE("own erase", t.c_cc[VERASE] = '#', "ab#c\n");
  CASE("erase disabled", t.c_cc[VERASE] = 0, "ab\x7f\n");
  CASE("utf8 erase iutf8", t.c_iflag |= IUTF8, "a\xc3\xa9\x7f" "b\n");
  CASE("utf8 erase no iutf8", t.c_iflag &= ~IUTF8, "a\xc3\xa9\x7f" "b\n");
  CASE("tab erase", , "a\t\x7f" "b\n");
  CASE("ctl erase", , "a\x01\x7f" "b\n");
  // echo flags
  CASE("-echo", t.c_lflag &= ~ECHO, "ab\x7f\n");
  CASE("-echo echonl", (t.c_lflag &= ~ECHO, t.c_lflag |= ECHONL), "ab\n");
  CASE("-echoe", t.c_lflag &= ~(ECHOE | ECHOKE), "ab\x7f\n");
  CASE("-echoke echok", (t.c_lflag &= ~ECHOKE, t.c_lflag |= ECHOK), "ab\x15\n");
  CASE("-echoke -echok", t.c_lflag &= ~(ECHOKE | ECHOK), "ab\x15\n");
  CASE("echoke", , "ab\x15\n");
  CASE("-echoctl", t.c_lflag &= ~ECHOCTL, "a\x01\x02\n");
  CASE("echoctl", , "a\x01\x1b\n");
  // non-canonical
  CASE("raw bytes", cfmakeraw(&t), "a\r\x03\x04\x7f\n");
  CASE("-icanon echo", t.c_lflag &= ~ICANON, "a\x7f\r\x04");
  // the longest line
  open_(&t); t.c_lflag &= ~ECHO; tcsetattr(s, TCSANOW, &t);
  { static char big[6000], in[8192]; memset(big, 'x', sizeof big); big[5999] = '\n'; write(m, big, 6000); usleep(100000); int r = read(s, in, sizeof in); printf("long line: %d, ends newline %d\n", r, r > 0 && in[r - 1] == '\n'); }
  shut();
  // signals from the line discipline, with the terminal as ours
  // in a child: it has to lead a session to have this terminal as its own
  pid_t pid = fork(); if (pid) { int st; waitpid(pid, &st, 0); printf("child ended %d\n", WIFEXITED(st)); return 0; }
  signal(SIGHUP, SIG_IGN); signal(SIGINT, hh); signal(SIGQUIT, hh); signal(SIGTSTP, hh);
  setsid();
  open_(&t); ioctl(s, TIOCSCTTY, 0);
  // without echo: what of it was still unread is dropped with the line on Linux
  t.c_lflag &= ~ECHO; base.c_lflag &= ~ECHO;
  feed("isig intr drops the line", &t, "ab\x03" "cd\n", -1); printf("  int %d\n", (int)ni);
  feed("quit susp", &t, "\x1c\x1a\n", -1); printf("  quit %d tstp %d\n", (int)nq, (int)ns);
  t.c_lflag |= NOFLSH; feed("noflsh keeps the line", &t, "ab\x03" "cd\n", -1); printf("  int %d\n", (int)ni);
  t = base; t.c_lflag &= ~ISIG; feed("-isig", &t, "ab\x03\x1c\x1a\n", -1); printf("  int %d quit %d tstp %d\n", (int)ni, (int)nq, (int)ns);
  t = base; t.c_iflag |= BRKINT; t.c_cc[VINTR] = 'k'; feed("own intr", &t, "abk\n", -1); printf("  int %d\n", (int)ni);
  shut();
  return 0;
}
