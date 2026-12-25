// build: fork
// A child ended by a signal that dumps core carries that bit in its status, where the program's limit allows a core file.
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

static void child(int sig) {
  pid_t pid = fork();
  if (pid == 0) {
    signal(sig, SIG_DFL);
    raise(sig);
    _exit(0);
  }
  int status = 0;
  waitpid(pid, &status, 0);
  printf("signal %d: signalled %d, the same %d, core %d\n", sig, WIFSIGNALED(status), WTERMSIG(status) == sig, WCOREDUMP(status) != 0);
}

static void by_waitid(int sig) {
  pid_t pid = fork();
  if (pid == 0) {
    raise(sig);
    _exit(0);
  }
  siginfo_t info = {0};
  waitid(P_PID, pid, &info, WEXITED);
  printf("waitid: dumped %d, killed %d, status %d\n", info.si_code == CLD_DUMPED, info.si_code == CLD_KILLED, info.si_status == sig);
}

int main(void) {
  struct rlimit limit;
  getrlimit(RLIMIT_CORE, &limit);
  limit.rlim_cur = 0;
  setrlimit(RLIMIT_CORE, &limit);
  child(SIGABRT);
  by_waitid(SIGQUIT);
  limit.rlim_cur = limit.rlim_max;
  setrlimit(RLIMIT_CORE, &limit);
  printf("core files allowed %d\n", limit.rlim_cur > 0);
  int sigs[] = {SIGABRT, SIGQUIT, SIGSEGV, SIGTERM, SIGKILL, SIGUSR1, SIGXFSZ};
  for (int i = 0; i < 7; i++) child(sigs[i]);
  by_waitid(SIGQUIT);
  by_waitid(SIGTERM);
  return 0;
}
