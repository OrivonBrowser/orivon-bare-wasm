// build: fork
// covers: f:posix_openpt f:grantpt f:unlockpt f:ptsname f:pselect
// What sshpass does: a child in a session of its own takes a pseudo-terminal as its terminal and asks /dev/tty for a password;
// the parent waits with pselect, SIGCHLD let in only while it waits, and types the password when it sees the question.
#include "common.h"
#include <termios.h>
#include <signal.h>
#include <sys/select.h>
#include <sys/wait.h>
#include <sys/ioctl.h>

static void on_child(int s) {}
static int ask(void) {
  int t = open("/dev/tty", O_RDWR); if (t < 0) { perror("tty"); return 20; }
  struct termios old, quiet; tcgetattr(t, &old); quiet = old; quiet.c_lflag &= ~ECHO; tcsetattr(t, TCSAFLUSH, &quiet);
  write(t, "password: ", 10);
  char line[64]; int n = read(t, line, sizeof line - 1); tcsetattr(t, TCSAFLUSH, &old);
  if (n <= 0) return 21;
  line[n] = 0; write(t, "\n", 1);
  return strcmp(line, "secret\n") == 0 ? 0 : 22;
}
int main(void) {
  signal(SIGCHLD, on_child);
  int m = posix_openpt(O_RDWR);
  fcntl(m, F_SETFL, O_NONBLOCK);
  R("grantpt", grantpt(m)); R("unlockpt", unlockpt(m));
  char name[64]; snprintf(name, sizeof name, "%s", ptsname(m));
  fflush(stdout);
  pid_t pid = fork();
  if (pid == 0) { setsid(); int s = open(name, O_RDWR); close(s); close(m); _exit(ask()); }
  int s = open(name, O_RDWR | O_NOCTTY);
  sigset_t block, none; sigemptyset(&none); sigemptyset(&block); sigaddset(&block, SIGCHLD); sigprocmask(SIG_SETMASK, &block, 0);
  char seen[512]; int have = 0, typed = 0, status = 0; pid_t done = 0;
  for (int i = 0; i < 100 && done == 0; i++) {
    fd_set r; FD_ZERO(&r); FD_SET(m, &r); struct timespec five = {5, 0};
    int k = pselect(m + 1, &r, 0, 0, &five, &none);
    if (k > 0) {
      int n = read(m, seen + have, sizeof seen - 1 - have); if (n > 0) have += n; seen[have] = 0;
      if (!typed && strstr(seen, "password:")) { write(m, "secret\n", 7); typed = 1; }
    }
    done = waitpid(pid, &status, WNOHANG);
  }
  printf("asked %d, echoed the password %d, child ended %d status %d\n", typed, strstr(seen, "secret") != 0, done == pid, WIFEXITED(status) ? WEXITSTATUS(status) : -1);
  return 0;
}
