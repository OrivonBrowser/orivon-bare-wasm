// Who a signal says sent it (si_code, si_pid, si_uid) by every way of sending one, and the last real-time signal.
// build: fork
// covers: f:getpid f:getuid f:kill f:pthread_kill f:pthread_self f:raise f:sigismember f:sigqueue f:syscall
#define _GNU_SOURCE
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/signalfd.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile siginfo_t got;
static volatile int count;
static void info(int s, siginfo_t *si, void *u) { got = *si; count++; }

static void say(const char *how) {
  printf("%s: signo %d code %d pid %d uid %d\n", how, got.si_signo == SIGUSR1, got.si_code,
         got.si_pid == getpid(), got.si_uid == getuid());
  memset((void *) &got, 0, sizeof got);
}

int main(void) {
  // A signal to the group reaches this program alone.
  setpgid(0, 0);
  struct sigaction sa = {0};
  sa.sa_sigaction = info;
  sa.sa_flags = SA_SIGINFO;
  sigaction(SIGUSR1, &sa, 0);
  sigaction(SIGPIPE, &sa, 0);
  sigaction(SIGRTMAX, &sa, 0);
  printf("has a user: %d\n", getuid() != 0);
  kill(getpid(), SIGUSR1); usleep(20000); say("kill");
  raise(SIGUSR1); say("raise");
  pthread_kill(pthread_self(), SIGUSR1); say("pthread_kill");
  syscall(SYS_tgkill, getpid(), getpid(), SIGUSR1); usleep(20000); say("tgkill");
  kill(0, SIGUSR1); usleep(20000); say("kill group");
  union sigval v = { .sival_int = 9 };
  sigqueue(getpid(), SIGUSR1, v); usleep(20000); say("sigqueue");

  int fds[2];
  pipe(fds);
  close(fds[0]);
  int wrote = write(fds[1], "x", 1);
  usleep(20000);
  printf("pipe: %d signo %d code %d pid %d uid %d\n", wrote, got.si_signo == SIGPIPE, got.si_code,
         got.si_pid == getpid(), got.si_uid == getuid());

  printf("rtmax %d\n", SIGRTMAX);
  memset((void *) &got, 0, sizeof got);
  int raised = raise(SIGRTMAX);
  printf("raise rtmax: %d signo %d\n", raised, got.si_signo == SIGRTMAX);
  sigset_t set, old, pending;
  sigemptyset(&set);
  sigaddset(&set, SIGRTMAX);
  sigprocmask(SIG_BLOCK, &set, &old);
  count = 0;
  kill(getpid(), SIGRTMAX);
  sigpending(&pending);
  printf("rtmax pending %d\n", sigismember(&pending, SIGRTMAX));
  siginfo_t si;
  int taken = sigwaitinfo(&set, &si);
  printf("rtmax waited %d code %d uid %d\n", taken == SIGRTMAX, si.si_code, si.si_uid == getuid());
  sigprocmask(SIG_SETMASK, &old, 0);

  sigemptyset(&set);
  sigaddset(&set, SIGUSR2);
  sigprocmask(SIG_BLOCK, &set, 0);
  int fd = signalfd(-1, &set, 0);
  struct signalfd_siginfo from;
  raise(SIGUSR2);
  read(fd, &from, sizeof from);
  printf("signalfd raise: code %d uid %d\n", from.ssi_code, from.ssi_uid == getuid());
  siginfo_t waited;
  raise(SIGUSR2);
  sigwaitinfo(&set, &waited);
  printf("waited raise: code %d pid %d uid %d\n", waited.si_code, waited.si_pid == getpid(), waited.si_uid == getuid());

  fflush(stdout);
  sigaction(SIGUSR1, &sa, 0);
  pid_t child = fork();
  if (child == 0) {
    usleep(50000);
    kill(getppid(), SIGUSR1);
    _exit(0);
  }
  while (waitpid(child, 0, 0) != child) {}
  printf("from child: code %d pid %d uid %d\n", got.si_code, got.si_pid == child, got.si_uid == getuid());
  return 0;
}
