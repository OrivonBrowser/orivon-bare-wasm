// build: fork
// An open folder of /proc/<pid> stands for that process where a pidfd is asked to signal.
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

static void send(const char *what, int fd, int sig) {
  errno = 0;
  long r = syscall(SYS_pidfd_send_signal, fd, sig, 0, 0);
  printf("%s: %ld %s\n", what, r, errno == EBADF ? "EBADF" : errno == ESRCH ? "ESRCH" : errno ? "other" : "none");
}

int main(void) {
  int self = open("/proc/self", O_DIRECTORY | O_CLOEXEC);
  send("itself", self, 0);
  send("a folder that is no process", open("/tmp", O_DIRECTORY), 0);
  send("a file of the process", open("/proc/self/status", O_RDONLY), 0);
  pid_t child = fork();
  if (child == 0) {
    for (;;) pause();
  }
  char path[64];
  snprintf(path, sizeof path, "/proc/%d", (int)child);
  int fd = open(path, O_DIRECTORY);
  send("the child", fd, SIGTERM);
  int status = 0;
  waitpid(child, &status, 0);
  printf("ended by SIGTERM %d\n", WIFSIGNALED(status) && WTERMSIG(status) == SIGTERM);
  send("the child once waited for", fd, 0);
  return 0;
}
