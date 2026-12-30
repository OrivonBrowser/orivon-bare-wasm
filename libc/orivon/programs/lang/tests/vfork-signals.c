// What a runtime does around vfork: every signal blocked, the child puts the dispositions back to default and execs, and the
// parent's own are as they were: an ignored SIGPIPE stays ignored, and the folder it is in too. A child whose exec fails
// says so on a pipe and ends.
// build: fork
// covers: f:chdir f:getcwd f:sigaction
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static void handled (int sig) { (void)sig; }

int main (int argc, char **argv) {
  if (argc > 1) return 0;
  if (chdir("/") != 0) return 1;
  signal(SIGPIPE, SIG_IGN);
  signal(SIGUSR1, handled);
  sigset_t all, old;
  sigfillset(&all);
  pthread_sigmask(SIG_SETMASK, &all, &old);
  pid_t child = vfork();
  if (child == 0) {
    for (int sig = 1; sig < NSIG; sig++) {
      struct sigaction now;
      if (sigaction(sig, NULL, &now) == 0 && now.sa_handler != SIG_DFL) {
        struct sigaction plain = { .sa_handler = SIG_DFL };
        sigaction(sig, &plain, NULL);
      }
    }
    if (chdir("/proc") != 0) _exit(9);
    pthread_sigmask(SIG_SETMASK, &old, NULL);
    char *args[] = { "/proc/self/exe", "child", NULL };
    execv("/proc/self/exe", args);
    _exit(127);
  }
  pthread_sigmask(SIG_SETMASK, &old, NULL);
  int status = 0;
  waitpid(child, &status, 0);
  printf("child ended: %d\n", WIFEXITED(status) ? WEXITSTATUS(status) : -1);
  char cwd[64];
  printf("still in the root: %d\n", getcwd(cwd, sizeof cwd) != NULL && strcmp(cwd, "/") == 0);
  int report[2];
  pipe2(report, O_CLOEXEC);
  child = vfork();
  if (child == 0) {
    char *args[] = { "none", NULL };
    close(report[0]);
    execv("/no/such/program", args);
    write(report[1], "x", 1);
    _exit(3);
  }
  close(report[1]);
  char heard[4];
  ssize_t got = read(report[0], heard, sizeof heard);
  waitpid(child, &status, 0);
  printf("a failed exec is heard: %zd, ended %d\n", got, WEXITSTATUS(status));
  struct sigaction now;
  sigaction(SIGPIPE, NULL, &now);
  printf("SIGPIPE still ignored: %d\n", now.sa_handler == SIG_IGN);
  sigaction(SIGUSR1, NULL, &now);
  printf("SIGUSR1 still handled: %d\n", now.sa_handler == handled);
  fflush(stdout);
  int ends[2];
  pipe(ends);
  close(ends[0]);
  ssize_t wrote = write(ends[1], "x", 1);
  printf("write to a broken pipe: %zd %d\n", wrote, errno == EPIPE);
  return 0;
}
