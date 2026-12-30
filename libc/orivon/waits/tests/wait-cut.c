// build: fork
// A blocking waitpid ends with EINTR when a signal is handled without SA_RESTART, whoever sends it: another thread with
// pthread_kill, a timer, or a process; with SA_RESTART it goes on waiting.
// covers: f:getppid f:kill f:pthread_kill
#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>
static volatile sig_atomic_t got;
static void handler(int s) { got++; }
static pthread_t waiter;
static volatile int done;
static void *poker(void *arg) {
  while (!done) { usleep(20000); if (!done) pthread_kill(waiter, SIGVTALRM); }
  return 0;
}
static void handle(int signal, int flags) {
  struct sigaction a; memset(&a, 0, sizeof a); a.sa_handler = handler; a.sa_flags = flags; sigaction(signal, &a, 0);
}
static pid_t child(int ms) {
  pid_t pid = fork();
  if (!pid) { usleep(ms * 1000); _exit(3); }
  return pid;
}
static void end(pid_t pid) { int status; kill(pid, SIGKILL); waitpid(pid, &status, 0); }
static void cut(const char *what, pid_t pid, pid_t which, int options) {
  int status = 0;
  pid_t r = waitpid(which, &status, options);
  printf("%s: %d %s, handled %d\n", what, r < 0 ? -1 : r == pid, r < 0 && errno == EINTR ? "EINTR" : "-", got > 0);
  got = 0;
}
int main(void) {
  pthread_t t;
  waiter = pthread_self();
  handle(SIGVTALRM, 0);
  pid_t pid = child(20000);
  pthread_create(&t, 0, poker, 0);
  cut("thread, waitpid of a child", pid, pid, 0);
  cut("thread, waitpid of any", pid, -1, 0);
  cut("thread, with WUNTRACED", pid, pid, WUNTRACED);
  done = 1; pthread_join(t, 0); end(pid);

  handle(SIGALRM, 0);
  pid = child(20000);
  alarm(1);
  cut("alarm", pid, pid, 0);
  struct itimerval once = {{0, 0}, {0, 100000}};
  setitimer(ITIMER_REAL, &once, 0);
  cut("setitimer", pid, pid, 0);
  int status;
  setitimer(ITIMER_REAL, &once, 0);
  pid_t r = wait(&status);
  printf("wait: %d %s\n", r < 0 ? -1 : 0, r < 0 && errno == EINTR ? "EINTR" : "-");
  setitimer(ITIMER_REAL, &once, 0);
  siginfo_t info;
  int w = waitid(P_PID, pid, &info, WEXITED);
  printf("waitid: %d %s\n", w, w < 0 && errno == EINTR ? "EINTR" : "-");
  end(pid); got = 0;

  handle(SIGALRM, SA_RESTART);
  pid = child(400);
  setitimer(ITIMER_REAL, &once, 0);
  cut("restarted", pid, pid, 0);

  handle(SIGUSR1, 0);
  pid = child(20000);
  pid_t other = fork();
  if (!other) { usleep(100000); kill(getppid(), SIGUSR1); _exit(0); }
  cut("process", pid, pid, 0);
  waitpid(other, &status, 0); end(pid);
  return 0;
}
