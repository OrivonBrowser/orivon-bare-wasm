// env: ORIVON_PREEMPT=1
// build: fork
// The same in the build with fork: a jump out of a loop, a return into it, and ^C at a terminal for a child that computes.
// covers: f:read f:signal
#include <pty.h>
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

static volatile sig_atomic_t hits;
static volatile unsigned long spin;
static sigjmp_buf env;
static void count(int s) { hits++; }
static void leave(int s) { siglongjmp(env, s); }
static void interrupted(int s) { write(1, "caught\n", 7); _exit(7); }
static void arm(int ms) { struct itimerval it = {{0, 0}, {0, ms * 1000}}; setitimer(ITIMER_REAL, &it, 0); }

static int computes_until(int want) { while (hits < want) spin++; return hits; }

int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  signal(SIGALRM, count);
  arm(100); printf("alarm in a loop: %d\n", computes_until(1));

  signal(SIGALRM, leave);
  for (int i = 0; i < 3; i++) {
    int s = sigsetjmp(env, 1);
    if (!s) { arm(50); for (;;) spin++; }
    printf("siglongjmp out of a loop: %d\n", s);
  }

  pid_t child = fork();
  if (child == 0) {
    signal(SIGALRM, count);
    hits = 0; arm(50); _exit(computes_until(1) + 2);
  }
  int status; waitpid(child, &status, 0);
  printf("child after fork: %d\n", WEXITSTATUS(status));

  for (int handled = 0; handled < 2; handled++) {
    int master; char seen[256] = {0}; size_t n = 0;
    child = forkpty(&master, 0, 0, 0);
    if (child == 0) {
      if (handled) signal(SIGINT, interrupted);
      write(1, "ready\n", 6);
      for (;;) spin++;
    }
    while (!strstr(seen, "ready") && n < sizeof seen - 1) { ssize_t r = read(master, seen + n, sizeof seen - 1 - n); if (r <= 0) break; n += r; }
    write(master, "\003", 1);
    while (n < sizeof seen - 1) { ssize_t r = read(master, seen + n, sizeof seen - 1 - n); if (r <= 0) break; n += r; }
    waitpid(child, &status, 0);
    printf("^C %s: caught %d, exit %d, signal %d\n", handled ? "with a handler" : "without", !!strstr(seen, "caught"),
      WIFEXITED(status) ? WEXITSTATUS(status) : -1, WIFSIGNALED(status) ? WTERMSIG(status) : 0);
    close(master);
  }
  return 0;
}
