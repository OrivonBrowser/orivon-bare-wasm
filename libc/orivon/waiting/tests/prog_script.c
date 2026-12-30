// build: fork
// covers: f:openpty f:poll f:login_tty
// What script(1) does: a command under a pseudo-terminal, its output copied out until the terminal ends, the child's end and
// window changes read from a signalfd.
#include "common.h"
#include <pty.h>
#include <utmp.h>
#include <termios.h>
#include <poll.h>
#include <signal.h>
#include <sys/signalfd.h>
#include <sys/ioctl.h>
#include <sys/wait.h>

int main(void) {
  sigset_t s; sigemptyset(&s); sigaddset(&s, SIGCHLD); sigaddset(&s, SIGWINCH); sigprocmask(SIG_BLOCK, &s, 0);
  int sfd = signalfd(-1, &s, SFD_CLOEXEC), m, sl; struct winsize w = {25, 90, 0, 0};
  openpty(&m, &sl, 0, 0, &w);
  fflush(stdout);
  pid_t pid = fork();
  if (pid == 0) {
    close(m); sigprocmask(SIG_UNBLOCK, &s, 0); login_tty(sl);
    struct winsize g; ioctl(0, TIOCGWINSZ, &g); printf("size %d %d\n", g.ws_row, g.ws_col);
    for (int i = 0; i < 3000; i++) printf("line %d\n", i);
    char name[32]; if (fgets(name, sizeof name, stdin)) printf("hello %s", name);
    fflush(stdout); _exit(4);
  }
  close(sl);
  static char all[1 << 17]; int have = 0, typed = 0, reaped = 0, status = 0, end = 0;
  struct pollfd p[2] = {{m, POLLIN, 0}, {sfd, POLLIN, 0}};
  while (!end) {
    int n = poll(p, 2, 5000); if (n <= 0) { printf("stalled %d\n", n); break; }
    if (p[0].revents) { int r = read(m, all + have, sizeof all - 1 - have); if (r > 0) have += r; else { end = 1; printf("terminal ended: %d %s\n", r, en(r ? errno : 0)); } all[have] = 0; if (!typed && strstr(all, "line 2999")) { write(m, "bob\n", 4); typed = 1; } }
    if (p[1].revents & POLLIN) { struct signalfd_siginfo si; read(sfd, &si, sizeof si); if (si.ssi_signo == SIGCHLD && waitpid(pid, &status, WNOHANG) == pid) reaped = 1; }
  }
  if (!reaped) waitpid(pid, &status, 0);
  int lines = 0; for (char *q = all; (q = strstr(q, "line ")); q++) lines++;
  printf("size %d, lines %d, hello %d, status %d\n", strstr(all, "size 25 90") != 0, lines, strstr(all, "hello bob") != 0, WEXITSTATUS(status));
  return 0;
}
