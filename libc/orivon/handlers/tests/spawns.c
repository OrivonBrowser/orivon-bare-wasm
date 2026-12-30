// Handlers that start programs and wait for them in a build without fork: SIGCHLD and SIGALRM over a wait and over a loop, posix_spawn(3).
// limit: 90
// covers: f:posix_spawn f:waitpid f:sigaction f:sigsuspend f:setitimer
#include "t.h"
#include <spawn.h>
static volatile sig_atomic_t started, reaped, wrong; static int want; static volatile unsigned long spin; static char *self;
static void start(void) { pid_t c; char n[8] = {'0' + started % 10, 0}; char *av[] = {self, n, 0}, *ev[] = {0}; if (posix_spawn(&c, self, 0, 0, av, ev)) wrong++; else started++; }
static void child(int s) { int e = errno, st; while (waitpid(-1, &st, WNOHANG) > 0) { if (!WIFEXITED(st) || WEXITSTATUS(st) > 9) wrong++; reaped++; if (started < want) start(); } errno = e; }
static volatile int ticks;
static void tick(int s) { pid_t c; int st; char *av[] = {self, "7", 0}, *ev[] = {0}; if (posix_spawn(&c, self, 0, 0, av, ev) || waitpid(c, &st, 0) != c || WEXITSTATUS(st) != 7) wrong++; ticks++; }
int main(int c, char **v) {
  if (c > 1) return v[1][0] - '0';
  self = "/proc/self/exe"; sigset_t chld, none; sigemptyset(&none); sigemptyset(&chld); sigaddset(&chld, SIGCHLD);
  for (int loop = 0; loop < 2; loop++) {
    sigprocmask(SIG_BLOCK, &chld, 0); on(SIGCHLD, child, SA_RESTART); started = reaped = 0; want = loop ? 50 : 200; for (int i = 0; i < 3; i++) start();
    if (loop) { sigprocmask(SIG_UNBLOCK, &chld, 0); while (reaped < want) spin++; } else while (reaped < want) sigsuspend(&none);
    SAY("%s: started %d reaped %d wrong %d", loop ? "a loop" : "sigsuspend", (int)started, (int)reaped, (int)wrong);
  }
  signal(SIGCHLD, SIG_DFL); on(SIGALRM, tick, SA_RESTART);
  for (int i = 0; i < 30; i++) { int t = ticks; every(ITIMER_REAL, 1000, 0); while (ticks == t) spin++; }
  SAY("alarms over a loop: %d wrong %d", ticks, (int)wrong);
  return 0;
}
