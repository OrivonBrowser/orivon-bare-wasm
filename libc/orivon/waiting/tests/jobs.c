// build: fork
// covers: f:tcgetpgrp f:tcsetpgrp f:tcgetsid f:vhangup o:SIOCGPGRP
#include "common.h"
#include <pty.h>
#include <termios.h>
#include <signal.h>
#include <poll.h>
#include <sys/wait.h>
#include <sys/ioctl.h>

static int m, s;
static volatile sig_atomic_t hup, cont;
static void h(int sig) { if (sig == SIGHUP) hup++; else cont++; }
static void state(const char *n, pid_t pid) {
  int st = 0; for (int i = 0; i < 100; i++) { pid_t r = waitpid(pid, &st, WNOHANG | WUNTRACED); if (r == pid) break; st = -1; usleep(30000); }
  if (st == -1) printf("%s: still running\n", n);
  else if (WIFSTOPPED(st)) printf("%s: stopped by %s\n", n, WSTOPSIG(st) == SIGTTIN ? "TTIN" : WSTOPSIG(st) == SIGTTOU ? "TTOU" : WSTOPSIG(st) == SIGTSTP ? "TSTP" : "another");
  else if (WIFEXITED(st)) printf("%s: exit %d\n", n, WEXITSTATUS(st));
  else printf("%s: signal %d\n", n, WTERMSIG(st));
}
static int session(void) {
  setsid(); if (ioctl(s, TIOCSCTTY, 0)) { printf("sctty %s\n", en(errno)); return 1; }
  printf("sid %d pgrp %d\n", tcgetsid(s) == getpid(), tcgetpgrp(s) == getpgrp());
  R("tcsetpgrp own", tcsetpgrp(s, getpgrp()));
  R("tcsetpgrp no such group", tcsetpgrp(s, 30000));
  R("tcsetpgrp negative", tcsetpgrp(s, -1));
  int g = 0; R("SIOCGPGRP on tty", ioctl(s, TIOCGPGRP, &g)); printf("group %d\n", g == getpgrp());
  // a job in the background reads
  pid_t p = fork();
  if (p == 0) { setpgid(0, 0); char c; int r = read(s, &c, 1); printf("background read got %d %c\n", r, r == 1 ? c : '?'); _exit(5); }
  setpgid(p, p); state("background reader", p);
  R("give it the terminal", tcsetpgrp(s, p)); printf("fg is it %d\n", tcgetpgrp(s) == p);
  write(m, "j\n", 2); kill(-p, SIGCONT); state("continued", p);
  signal(SIGTTOU, SIG_IGN); R("take it back", tcsetpgrp(s, getpgrp())); signal(SIGTTOU, SIG_DFL);
  // writes pass without TOSTOP
  p = fork(); if (p == 0) { setpgid(0, 0); _exit(write(s, "w", 1) == 1 ? 6 : 7); }
  setpgid(p, p); state("background writer", p);
  struct termios t; tcgetattr(s, &t); t.c_lflag |= TOSTOP; tcsetattr(s, TCSANOW, &t);
  p = fork(); if (p == 0) { setpgid(0, 0); _exit(write(s, "w", 1) == 1 ? 6 : 7); }
  setpgid(p, p); state("with tostop", p); kill(p, SIGKILL); state("killed", p);
  p = fork(); if (p == 0) { setpgid(0, 0); signal(SIGTTOU, SIG_IGN); _exit(write(s, "w", 1) == 1 ? 6 : 7); }
  setpgid(p, p); state("tostop, ignoring", p);
  p = fork(); if (p == 0) { setpgid(0, 0); struct termios u; tcgetattr(s, &u); tcsetattr(s, TCSANOW, &u); _exit(6); }
  setpgid(p, p); state("background tcsetattr", p); kill(p, SIGKILL); state("killed", p);
  p = fork(); if (p == 0) { setpgid(0, 0); signal(SIGTTIN, SIG_IGN); char c; errno = 0; int r = read(s, &c, 1); printf("ignoring TTIN: %d %s\n", r, en(errno)); _exit(8); }
  setpgid(p, p); state("reader ignoring", p);
  t.c_lflag &= ~TOSTOP; tcsetattr(s, TCSANOW, &t);
  signal(SIGTTOU, SIG_IGN);
  // ^Z stops the foreground job
  p = fork(); if (p == 0) { setpgid(0, 0); signal(SIGTSTP, SIG_DFL); usleep(3000000); _exit(9); }
  setpgid(p, p); tcsetpgrp(s, p); usleep(100000); write(m, "\x1a", 1); state("suspended", p); kill(p, SIGKILL); state("killed", p);
  p = fork(); if (p == 0) { setpgid(0, 0); signal(SIGINT, SIG_DFL); usleep(3000000); _exit(9); }
  setpgid(p, p); tcsetpgrp(s, p); usleep(100000); write(m, "\x03", 1); state("interrupted", p);
  tcsetpgrp(s, getpgrp());
  // the master goes away
  signal(SIGHUP, h); signal(SIGCONT, h);
  close(m); usleep(200000);
  printf("hangup: hup %d cont %d\n", hup > 0, cont > 0);
  char c; errno = 0; int r = read(s, &c, 1); printf("read after hangup: %d %s\n", r, en(errno));
  errno = 0; r = write(s, "x", 1); printf("write after hangup: %d %s\n", r, en(errno));
  return 0;
}
int main(void) {
  signal(SIGHUP, SIG_IGN);
  // a terminal that is not the caller's
  openpty(&m, &s, 0, 0, 0);
  errno = 0; int r = tcgetpgrp(s); printf("tcgetpgrp not ours: %d %s\n", r, en(errno));
  errno = 0; r = tcgetsid(s); printf("tcgetsid not ours: %d %s\n", r, en(errno));
  R("tcsetpgrp not ours", tcsetpgrp(s, getpgrp()));
  int fd = open("reg", O_CREAT | O_RDWR, 0600);
  R("tcgetpgrp file", tcgetpgrp(fd)); R("tcsetpgrp file", tcsetpgrp(fd, 1)); R("tcgetsid file", tcgetsid(fd));
  R("tcgetpgrp -1", tcgetpgrp(-1)); R("tcgetsid -1", tcgetsid(-1));
  R("vhangup as a plain user", vhangup());
  unlink("reg"); fflush(stdout);
  pid_t p = fork();
  if (p == 0) _exit(session());
  close(m);
  int st; waitpid(p, &st, 0); printf("session %d %d\n", WIFEXITED(st), WEXITSTATUS(st));
  return 0;
}
