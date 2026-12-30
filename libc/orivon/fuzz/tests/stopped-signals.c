// covers: f:kill f:waitid f:waitpid
// build: fork
// A stopped child takes a signal that would end it only when it goes on, the lowest number of those that wait first.
#define _GNU_SOURCE
#include <signal.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/wait.h>

int main(void) {
  pid_t child = fork();
  if (!child)
    for (;;) pause();
  kill(child, SIGSTOP);
  siginfo_t s;
  waitid(P_PID, child, &s, WSTOPPED | WNOWAIT);
  kill(child, SIGUSR2);
  kill(child, SIGHUP);
  usleep(100000);
  int status = 0;
  printf("while stopped: %d\n", (int)waitpid(child, &status, WNOHANG));
  kill(child, SIGCONT);
  waitpid(child, &status, 0);
  printf("gone on: killed by %s\n", !WIFSIGNALED(status) ? "nothing" : WTERMSIG(status) == SIGHUP ? "HUP" : WTERMSIG(status) == SIGUSR2 ? "USR2" : "another");
  return 0;
}
