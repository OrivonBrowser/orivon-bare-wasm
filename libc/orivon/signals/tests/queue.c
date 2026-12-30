// build: fork
// covers: f:fork f:getpid f:getppid f:kill f:pause f:raise f:sigismember f:sigpending f:sigqueue f:sigtimedwait f:sigwait f:sigwaitinfo f:wait
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
static char seen[2][128];
static void info(int s, siginfo_t *si, void *u) { char *line = seen[s >= SIGRTMIN]; sprintf(line + strlen(line), " [%d %d %d %d]", si->si_signo == s, si->si_code, si->si_value.sival_int, si->si_pid == getpid()); }
static void *waiter(void *arg) {
  sigset_t set; sigemptyset(&set); sigaddset(&set, SIGTERM); sigaddset(&set, SIGUSR1);
  for (;;) { int sig = 0; int r = sigwait(&set, &sig); printf("thread got %d %s\n", r, sig == SIGTERM ? "TERM" : "USR1"); fflush(stdout); if (sig == SIGTERM) return 0; }
}
int main(void) {
  sigset_t set, old, pend; struct sigaction sa = {0};
  sa.sa_sigaction = info; sa.sa_flags = SA_SIGINFO; sigfillset(&sa.sa_mask);
  int rt = SIGRTMIN + 1;
  printf("rtmin ok %d max %d\n", SIGRTMIN >= 32 && SIGRTMIN <= 36, SIGRTMAX >= 63);
  sigaction(rt, &sa, 0); sigaction(rt + 1, &sa, 0); sigaction(SIGUSR1, &sa, 0);
  sigfillset(&set); sigprocmask(SIG_BLOCK, &set, &old);
  union sigval v;
  v.sival_int = 1; sigqueue(getpid(), rt + 1, v);
  v.sival_int = 2; sigqueue(getpid(), rt, v);
  v.sival_int = 3; sigqueue(getpid(), rt, v);
  v.sival_int = 4; sigqueue(getpid(), SIGUSR1, v);
  v.sival_int = 5; sigqueue(getpid(), SIGUSR1, v);
  sigpending(&pend); printf("pending %d %d %d %d\n", sigismember(&pend, rt), sigismember(&pend, rt+1), sigismember(&pend, SIGUSR1), sigismember(&pend, SIGUSR2));
  sigprocmask(SIG_SETMASK, &old, 0);
  printf("rt%s\nstd%s\n", seen[1], seen[0]);
  /* sigwaitinfo and sigtimedwait */
  sigemptyset(&set); sigaddset(&set, rt); sigaddset(&set, SIGUSR2); sigprocmask(SIG_BLOCK, &set, 0);
  v.sival_int = 7; sigqueue(getpid(), rt, v); v.sival_int = 8; sigqueue(getpid(), rt, v);
  siginfo_t si;
  int r = sigwaitinfo(&set, &si); printf("wait %d %d code %d\n", r == rt, si.si_value.sival_int, si.si_code);
  r = sigwaitinfo(&set, &si); printf("wait %d %d\n", r == rt, si.si_value.sival_int);
  struct timespec zero = {0,0}, tenth = {0,100000000};
  r = sigtimedwait(&set, &si, &zero); printf("empty %d %d\n", r, errno == EAGAIN);
  r = sigtimedwait(&set, &si, &tenth); printf("empty %d %d\n", r, errno == EAGAIN);
  raise(SIGUSR2); r = sigtimedwait(&set, &si, &tenth); printf("raised %d pid %d\n", r == SIGUSR2, si.si_pid == getpid());
  kill(getpid(), SIGUSR2); r = sigwaitinfo(&set, &si); printf("killed %d code %d\n", r == SIGUSR2, si.si_code);
  /* from a child */
  fflush(stdout);
  pid_t child = fork();
  if (!child) { union sigval w; w.sival_int = 42; usleep(100000); sigqueue(getppid(), rt, w); _exit(3); }
  r = sigwaitinfo(&set, &si); printf("child sent %d %d from child %d\n", r == rt, si.si_value.sival_int, si.si_pid == child);
  waitpid(child, 0, 0);
  /* SIGCHLD's information */
  sigemptyset(&set); sigaddset(&set, SIGCHLD); sigprocmask(SIG_BLOCK, &set, 0);
  fflush(stdout);
  child = fork(); if (!child) _exit(5);
  r = sigwaitinfo(&set, &si); printf("chld %d code %d status %d pid %d\n", r == SIGCHLD, si.si_code, si.si_status, si.si_pid == child);
  waitpid(child, 0, 0);
  fflush(stdout);
  child = fork(); if (!child) { pause(); _exit(0); }
  usleep(100000); kill(child, SIGKILL);
  r = sigwaitinfo(&set, &si); printf("chld %d code %d status %d\n", r == SIGCHLD, si.si_code, si.si_status);
  waitpid(child, 0, 0);
  signal(SIGCHLD, SIG_IGN);
  fflush(stdout);
  child = fork(); if (!child) _exit(5);
  r = wait(0); printf("ignored chld: wait %d %d\n", r, errno == ECHILD);
  /* a thread that takes the process's signals */
  sigemptyset(&set); sigaddset(&set, SIGTERM); sigaddset(&set, SIGUSR1); sigprocmask(SIG_BLOCK, &set, 0);
  pthread_t th; pthread_create(&th, 0, waiter, 0);
  usleep(100000); kill(getpid(), SIGUSR1); usleep(100000); pthread_kill(th, SIGUSR1); usleep(100000); kill(getpid(), SIGTERM);
  pthread_join(th, 0);
  int bad = sigqueue(getpid(), 99, v); printf("bad %d %d\n", bad, errno == EINVAL);
  return 0;
}
