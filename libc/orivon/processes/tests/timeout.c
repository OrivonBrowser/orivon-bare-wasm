// As timeout(1) and a supervisor do: a child in its own group, an alarm, TERM then KILL, the status passed on; SIGINT forwarded while waiting.
// build: fork
// limit: 60
// covers: f:fork f:wait4 f:execv
#include "common.h"
#include <sys/resource.h>
static volatile pid_t child;
static volatile sig_atomic_t timed_out, forwarded;
static void onalarm(int s) { (void)s; timed_out++; kill(child, timed_out > 1 ? SIGKILL : SIGTERM); if (timed_out == 1) alarm(1); }
static void forward(int s) { forwarded++; kill(child, s); }

static void run(const char *label, const char *mode, int seconds) {
  timed_out = 0;
  struct sigaction a; memset(&a, 0, sizeof a); a.sa_handler = onalarm; sigaction(SIGALRM, &a, 0);
  a.sa_handler = forward; sigaction(SIGINT, &a, 0); sigaction(SIGTERM, &a, 0);
  fflush(stdout);
  child = fork();
  if (child == 0) { signal(SIGINT, SIG_DFL); signal(SIGTERM, SIG_DFL); char *av[] = {"x", (char *)mode, 0}; execv("/proc/self/exe", av); _exit(126); }
  alarm(seconds);
  int st; struct rusage u; pid_t p;
  while ((p = wait4(child, &st, 0, &u)) < 0 && errno == EINTR) {}
  alarm(0);
  printf("%s: waited %d timed out %d forwarded %d\n", label, p == child, (int)timed_out, (int)forwarded);
  status(label, st);
}
int main(int argc, char **argv) {
  if (argc > 1) {
    if (!strcmp(argv[1], "quick")) return 3;
    if (!strcmp(argv[1], "sleep")) { sleep(30); return 0; }
    if (!strcmp(argv[1], "stubborn")) { signal(SIGTERM, SIG_IGN); for (;;) sleep(1); }
    if (!strcmp(argv[1], "busy")) { signal(SIGTERM, SIG_IGN); volatile unsigned n = 0; for (;;) n++; }
    if (!strcmp(argv[1], "interrupt")) { usleep(100000); kill(getppid(), SIGINT); sleep(30); return 0; }
    return 9;
  }
  run("quick", "quick", 10);
  run("sleeper", "sleep", 1);
  run("ignores TERM", "stubborn", 1);
  run("busy and ignores TERM", "busy", 1);
  run("interrupted", "interrupt", 10);
  return 0;
}
