// build: fork
// covers: f:openpty f:posix_openpt f:grantpt f:unlockpt f:ptsname f:ptsname_r f:ttyname f:ttyname_r f:isatty f:ctermid f:forkpty f:login_tty f:tcgetwinsize f:tcsetwinsize
#include "common.h"
#include <pty.h>
#include <utmp.h>
#include <termios.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <signal.h>
#include <poll.h>

#ifdef __GLIBC__
#if !__GLIBC_PREREQ(2, 42)
// This computer's C library is older than the two calls: they are the two ioctls.
static int tcgetwinsize(int fd, struct winsize *w) { return ioctl(fd, TIOCGWINSZ, w); }
static int tcsetwinsize(int fd, const struct winsize *w) { return ioctl(fd, TIOCSWINSZ, w); }
#endif
#endif
static volatile sig_atomic_t winch;
static void h(int s) { winch++; }
static int readn(int fd, char *b, int max) { int n = 0; struct pollfd p = {fd, POLLIN, 0}; while (n < max - 1 && poll(&p, 1, 300) == 1) { int r = read(fd, b + n, max - 1 - n); if (r <= 0) break; n += r; } b[n] = 0; return n; }
static void show(const char *n, const char *s) { printf("%s: \"", n); for (; *s; s++) if (*s == '\n') printf("\\n"); else if (*s == '\r') printf("\\r"); else if ((unsigned char)*s < 32 || *s == 127) printf("\\x%02x", *s); else putchar(*s); printf("\"\n"); }

int main(void) {
  char name[64], small[4];
  int fd = open("reg", O_CREAT | O_RDWR, 0600), p[2]; pipe(p);
  R("isatty file", isatty(fd)); R("isatty pipe", isatty(p[0])); R("isatty -1", isatty(-1));
  char *got; errno = 0; got = ttyname(fd); printf("ttyname file: %d %s\n", !!got, en(errno));
  errno = 0; got = ttyname(-1); printf("ttyname -1: %d %s\n", !!got, en(errno));
  printf("ttyname_r file: %s\n", en(ttyname_r(fd, name, sizeof name)));
  printf("ttyname_r -1: %s\n", en(ttyname_r(-1, name, sizeof name)));
  struct winsize ws;
  R("tcgetwinsize file", tcgetwinsize(fd, &ws)); R("tcgetwinsize -1", tcgetwinsize(-1, &ws));
  printf("ctermid: %s\n", ctermid(NULL)); char ct[L_ctermid]; printf("ctermid buf: %d %s\n", ctermid(ct) == ct, ct);

  int m = posix_openpt(O_RDWR | O_NOCTTY);
  printf("posix_openpt: %s\n", m >= 0 ? "ok" : en(errno));
  R("isatty master", isatty(m));
  errno = 0; int e = open("/dev/nothing", O_RDWR); (void)e;
  R("slave before unlock", (ptsname_r(m, name, sizeof name), open(name, O_RDWR | O_NOCTTY)) < 0 ? -1 : 0);
  R("grantpt", grantpt(m)); R("unlockpt", unlockpt(m));
  char *n = ptsname(m); printf("ptsname under /dev/pts: %d\n", n && !strncmp(n, "/dev/pts/", 9));
  printf("ptsname_r: %s\n", en(ptsname_r(m, name, sizeof name))); printf("same %d\n", !strcmp(n, name));
  printf("ptsname_r small: %s\n", en(ptsname_r(m, small, sizeof small)));
  errno = 0; got = ptsname(fd); printf("ptsname file: %d %s\n", !!got, en(errno)); printf("ptsname_r file: %s\n", en(ptsname_r(fd, name, sizeof name)));
  ptsname_r(m, name, sizeof name);
  int s = open(name, O_RDWR | O_NOCTTY); printf("slave: %s\n", s >= 0 ? "ok" : en(errno));
  R("isatty slave", isatty(s));
  printf("ttyname slave: %d\n", ttyname(s) && !strcmp(ttyname(s), name));
  printf("ttyname_r slave: %s", en(ttyname_r(s, name, sizeof name))); printf(" %d\n", !strcmp(name, ptsname(m)));
  printf("ttyname_r small: %s\n", en(ttyname_r(s, small, sizeof small)));
  struct stat st; stat(name, &st); printf("slave is chr %d, mode %o, mine %d\n", S_ISCHR(st.st_mode), st.st_mode & 0600, st.st_uid == getuid());
  struct stat st2; fstat(s, &st2); printf("fstat same node %d\n", st.st_rdev == st2.st_rdev && st.st_ino == st2.st_ino);
  R("access slave", access(name, R_OK | W_OK));
  // the size
  R("get size", tcgetwinsize(s, &ws));
  struct winsize set = {30, 100, 7, 9};
  R("set size on master", tcsetwinsize(m, &set));
  tcgetwinsize(s, &ws); printf("slave sees %d %d %d %d\n", ws.ws_row, ws.ws_col, ws.ws_xpixel, ws.ws_ypixel);
  set = (struct winsize){65535, 65535, 0, 0}; R("set huge on slave", tcsetwinsize(s, &set));
  tcgetwinsize(m, &ws); printf("master sees %d %d\n", ws.ws_row, ws.ws_col);
  R("set on file", tcsetwinsize(fd, &set)); R("set on -1", tcsetwinsize(-1, &set));
  R("get bad pointer", ioctl(s, TIOCGWINSZ, (void *)-64));
  close(s); close(m);
  R("slave after master closed", open(name, O_RDWR | O_NOCTTY) < 0 ? -1 : 0);

  // openpty with settings
  int am, as; struct termios t; char on[64];
  memset(&t, 0, sizeof t); t.c_cflag = CS8 | CREAD; cfsetspeed(&t, B9600); set = (struct winsize){11, 22, 0, 0};
  R("openpty", openpty(&am, &as, on, &t, &set));
  printf("name %d\n", !strcmp(on, ttyname(as)));
  struct termios g; tcgetattr(as, &g); printf("echo %d icanon %d speed %d\n", !!(g.c_lflag & ECHO), !!(g.c_lflag & ICANON), cfgetospeed(&g) == B9600);
  tcgetwinsize(as, &ws); printf("size %d %d\n", ws.ws_row, ws.ws_col);
  close(am); close(as);
  R("openpty NULLs", openpty(&am, &as, NULL, NULL, NULL));
  tcgetattr(as, &g); printf("default echo %d icanon %d isig %d onlcr %d icrnl %d\n", !!(g.c_lflag & ECHO), !!(g.c_lflag & ICANON), !!(g.c_lflag & ISIG), !!(g.c_oflag & ONLCR), !!(g.c_iflag & ICRNL));
  printf("cc intr %d quit %d erase %d kill %d eof %d min %d time %d start %d stop %d susp %d\n", g.c_cc[VINTR], g.c_cc[VQUIT], g.c_cc[VERASE], g.c_cc[VKILL], g.c_cc[VEOF], g.c_cc[VMIN], g.c_cc[VTIME], g.c_cc[VSTART], g.c_cc[VSTOP], g.c_cc[VSUSP]);
  close(am); close(as);

  // forkpty
  signal(SIGHUP, SIG_IGN);
  int fm; char fname[64]; set = (struct winsize){40, 50, 0, 0};
  fflush(stdout);
  pid_t pid = forkpty(&fm, fname, NULL, &set);
  if (pid == 0) {
    struct winsize w; tcgetwinsize(0, &w);
    printf("tty %d %d %d leader %d size %d %d fg %d\n", isatty(0), isatty(1), isatty(2), getsid(0) == getpid(), w.ws_row, w.ws_col, tcgetpgrp(0) == getpgrp());
    int c = open("/dev/tty", O_RDWR); printf("dev tty %d\n", c >= 0 && isatty(c));
    signal(SIGWINCH, h); printf("ready\n"); fflush(stdout);
    char line[32]; if (!fgets(line, sizeof line, stdin)) _exit(9);
    tcgetwinsize(0, &w); printf("winch %d now %d %d got %s", (int)winch > 0, w.ws_row, w.ws_col, line);
    _exit(3);
  }
  printf("forkpty: %d\n", pid > 0);
  char out[1024]; readn(fm, out, sizeof out); show("child", out);
  printf("name under pts %d\n", !strncmp(fname, "/dev/pts/", 9));
  set = (struct winsize){41, 51, 0, 0}; tcsetwinsize(fm, &set); usleep(200000);
  write(fm, "go\n", 3); readn(fm, out, sizeof out); show("after", out);
  int status; waitpid(pid, &status, 0); printf("status %d %d\n", WIFEXITED(status), WEXITSTATUS(status));
  char c; R("master read after child gone", read(fm, &c, 1));
  close(fm);

  // login_tty
  openpty(&am, &as, NULL, NULL, NULL);
  fflush(stdout);
  if ((pid = fork()) == 0) {
    int r = login_tty(as);
    printf("login_tty %d leader %d tty %d closed %d\n", r, getsid(0) == getpid(), isatty(0) && isatty(1) && isatty(2), as <= 2 || (fcntl(as, F_GETFD) == -1));
    fflush(stdout); _exit(0);
  }
  close(as); waitpid(pid, &status, 0); readn(am, out, sizeof out); show("login", out); close(am);
  fflush(stdout);
  if ((pid = fork()) == 0) { R("login_tty file", login_tty(fd)); fflush(stdout); _exit(0); }
  waitpid(pid, 0, 0);
  unlink("reg");
  return 0;
}
