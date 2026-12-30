// A server's SIGCHLD handler reaps and starts the next worker from inside itself; no child is lost, waitpid(2), signal(7).
// build: fork
// limit: 120
// covers: f:waitpid f:fork f:sigaction f:sigsuspend
#include "t.h"
#define ROUNDS 1000

static volatile sig_atomic_t started, reaped, wrong, refused;
static volatile unsigned long spin;
static void start(void) {
  int n = started;
  pid_t c = fork();
  if (c == 0) _exit(n % 50);
  if (c < 0) { refused++; return; }
  started++;
}
static int want;
static void child(int s) {
  int e = errno, st;
  pid_t p;
  while ((p = waitpid(-1, &st, WNOHANG)) > 0) {
    if (!WIFEXITED(st) || WEXITSTATUS(st) >= 50) wrong++;
    reaped++;
    if (started < want) start();
  }
  errno = e;
}
static void told(const char *what) { SAY("%s: started %d reaped %d wrong %d refused %d", what, (int)started, (int)reaped, (int)wrong, (int)refused); }
static void begin(int n, int first) {
  sigset_t c, o;
  sigemptyset(&c); sigaddset(&c, SIGCHLD);
  started = reaped = wrong = refused = 0; want = n;
  on(SIGCHLD, child, SA_RESTART | SA_NOCLDSTOP);
  sigprocmask(SIG_BLOCK, &c, &o);
  for (int i = 0; i < first; i++) start();
  sigprocmask(SIG_SETMASK, &o, NULL);
}

int main(void) {
  sigset_t c, none;
  sigemptyset(&none); sigemptyset(&c); sigaddset(&c, SIGCHLD);
  /* waits with sigsuspend, four workers at a time */
  sigprocmask(SIG_BLOCK, &c, NULL);
  started = 0;
  begin(ROUNDS, 4);
  while (reaped < ROUNDS) sigsuspend(&none);
  told("sigsuspend");
  sigprocmask(SIG_UNBLOCK, &c, NULL);
  /* waits in a call that goes on after the handler */
  int p[2]; pipe(p);
  begin(200, 3);
  { pid_t w = fork();
    if (w == 0) { signal(SIGCHLD, SIG_DFL); struct timespec t = {1, 500000000}; nanosleep(&t, NULL); write(p[1], "x", 1); _exit(0); }
    char ch = 0; ssize_t r;
    while (reaped < 150) { struct timespec t = {0, 1000000}; nanosleep(&t, NULL); }
    r = read(p[0], &ch, 1);
    SAY("read across the handlers: %d %c", (int)r, ch);
    while (reaped < 201) { struct timespec t = {0, 1000000}; nanosleep(&t, NULL); } }
  told("read");
  /* computes, and calls nothing (a program that knows no timer is not interrupted there) */
  begin(100, 2);
  every(ITIMER_VIRTUAL, 0, 0);
  while (reaped < 100) spin++;
  told("a loop");
  /* none is left */
  signal(SIGCHLD, SIG_DFL);
  errno = 0; int r = waitpid(-1, NULL, 0); SAY("left: %d %s", r, errno == ECHILD ? "ECHILD" : "?");
  /* handler that waits for the children of an earlier one: SIG_IGN reaps by itself */
  signal(SIGCHLD, SIG_IGN);
  for (int i = 0; i < 20; i++) if (fork() == 0) _exit(1);
  errno = 0; r = wait(NULL); SAY("ignored: %d %s", r, errno == ECHILD ? "ECHILD" : "?");
  return 0;
}
