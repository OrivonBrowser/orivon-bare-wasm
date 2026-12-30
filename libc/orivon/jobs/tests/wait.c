// build: fork
// Waiting: exit and signal statuses, stop and continue, waitid with WNOWAIT, and a handler with and without SA_RESTART.
// covers: f:getuid f:kill f:wait f:waitid f:waitpid
#define _GNU_SOURCE
#include "errname.h"
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile int children_told;
static void on_child(int sig) { children_told++; }
static void on_alarm(int sig) {}

static const char *text(int status, char *out) {
  if (WIFEXITED(status)) sprintf(out, "exited %d", WEXITSTATUS(status));
  else if (WIFSIGNALED(status)) sprintf(out, "killed %d", WTERMSIG(status));
  else if (WIFSTOPPED(status)) sprintf(out, "stopped %d", WSTOPSIG(status));
  else if (WIFCONTINUED(status)) sprintf(out, "continued");
  else sprintf(out, "?");
  return out;
}

static pid_t sleeper(void) {
  pid_t pid = fork();
  if (pid == 0) for (;;) pause();
  return pid;
}

int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  char out[32];
  int status = 0, ok;
  pid_t pid = fork();
  if (pid == 0) _exit(7);
  ok = wait(&status) == pid; printf("wait: %d %s\n", ok, text(status, out));

  pid = sleeper();
  printf("WNOHANG while running: %d\n", (int)waitpid(pid, &status, WNOHANG));
  usleep(200000);
  kill(pid, SIGSTOP);
  ok = waitpid(pid, &status, WUNTRACED) == pid; printf("stop: %d %s\n", ok, text(status, out));
  printf("stop told once: %d\n", (int)waitpid(pid, &status, WNOHANG | WUNTRACED));
  kill(pid, SIGCONT);
  ok = waitpid(pid, &status, WCONTINUED) == pid; printf("cont: %d %s\n", ok, text(status, out));
  kill(pid, SIGTSTP);
  ok = waitpid(pid, &status, WUNTRACED) == pid; printf("tstp: %d %s\n", ok, text(status, out));
  kill(pid, SIGKILL);
  ok = waitpid(pid, &status, 0) == pid; printf("kill ends a stopped one: %d %s\n", ok, text(status, out));

  pid = sleeper();
  usleep(200000);
  kill(pid, SIGSTOP);
  waitpid(pid, &status, WUNTRACED);
  kill(pid, SIGTERM);
  usleep(200000);
  printf("term waits for a stopped one: %d\n", (int)waitpid(pid, &status, WNOHANG));
  kill(pid, SIGCONT);
  ok = waitpid(pid, &status, 0) == pid; printf("then: %d %s\n", ok, text(status, out));

  pid = fork();
  if (pid == 0) _exit(3);
  siginfo_t info;
  memset(&info, 0, sizeof info);
  printf("waitid WNOWAIT: %d\n", waitid(P_PID, pid, &info, WEXITED | WNOWAIT));
  printf("info: signo %d code %d status %d pid %d uid %d\n", info.si_signo == SIGCHLD, info.si_code, info.si_status, info.si_pid == pid, info.si_uid == getuid());
  printf("still there: %d\n", waitid(P_ALL, 0, &info, WEXITED));
  errno = 0;
  ok = waitid(P_ALL, 0, &info, WEXITED);
  printf("gone: %d %s\n", ok, errname(errno));
  errno = 0;
  ok = waitid(P_ALL, 0, &info, WNOHANG);
  printf("no event asked: %d %s\n", ok, errname(errno));

  pid = sleeper();
  memset(&info, 0, sizeof info);
  printf("waitid nothing yet: %d %d\n", waitid(P_PID, pid, &info, WEXITED | WNOHANG), info.si_pid);
  usleep(200000);
  kill(pid, SIGSTOP);
  waitid(P_PID, pid, &info, WSTOPPED);
  printf("waitid stopped: code %d status %d\n", info.si_code, info.si_status);
  kill(pid, SIGCONT);
  waitid(P_PID, pid, &info, WCONTINUED);
  printf("waitid continued: code %d status %d\n", info.si_code, info.si_status);
  kill(pid, SIGKILL);
  waitid(P_PID, pid, &info, WEXITED);
  printf("waitid killed: code %d status %d\n", info.si_code, info.si_status);

  struct sigaction action = { .sa_handler = on_child, .sa_flags = SA_NOCLDSTOP | SA_RESTART };
  sigaction(SIGCHLD, &action, 0);
  pid = sleeper();
  usleep(200000);
  kill(pid, SIGSTOP);
  waitpid(pid, &status, WUNTRACED);
  printf("SA_NOCLDSTOP, told of a stop: %d\n", children_told);
  kill(pid, SIGKILL);
  waitpid(pid, &status, 0);
  usleep(100000);
  printf("told of the end: %d\n", children_told);

  pid = sleeper();
  struct sigaction interrupting = { .sa_handler = on_alarm };
  sigaction(SIGALRM, &interrupting, 0);
  alarm(1);
  errno = 0;
  ok = (int)waitpid(pid, &status, 0);
  printf("interrupted: %d %s\n", ok, errname(errno));
  interrupting.sa_flags = SA_RESTART;
  sigaction(SIGALRM, &interrupting, 0);
  pid_t killer = fork();
  if (killer == 0) { sleep(2); kill(pid, SIGKILL); _exit(0); }
  alarm(1);
  ok = waitpid(pid, &status, 0) == pid; printf("restarted: %d %s\n", ok, text(status, out));
  return 0;
}
