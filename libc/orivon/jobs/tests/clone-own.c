// clone with a function and a stack of its own and no sharing flags: a fork that starts somewhere else.
// What shares memory and is no thread is not tried: it answers EINVAL here.
// build: fork
#define _GNU_SOURCE
#include "errname.h"
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

static int value = 1;
static int report[2];

static int child(void *arg) {
  value = 2;
  dprintf(1, "child: %s, pid differs %d, parent's %d\n", (char *)arg, getpid() != atoi(getenv("PARENT")), getppid() == atoi(getenv("PARENT")));
  return 7;
}

static int slow(void *unused) {
  usleep(200000);
  write(report[1], "c", 1);
  return 3;
}

// What the parent says of a child is said once the child has ended, so that the two never write in either order.
static void reap(pid_t pid) {
  int status = 0;
  pid_t got = waitpid(pid, &status, __WALL);
  printf("clone %d\n", pid > 0);
  printf("waited %d, exited %d with %d, signalled %d\n", got == pid, WIFEXITED(status), WEXITSTATUS(status), WIFSIGNALED(status) ? WTERMSIG(status) : 0);
}

int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  char pid[16];
  snprintf(pid, sizeof pid, "%d", getpid());
  setenv("PARENT", pid, 1);
  size_t size = 256 * 1024;
  char *stack = malloc(size), *top = stack + size;

  int made = clone(child, top, SIGCHLD, "hello");
  reap(made);
  printf("parent's value %d\n", value);

  made = clone(child, top, 0, "no exit signal");
  reap(made);

  pipe(report);
  made = clone(slow, top, CLONE_VFORK | SIGCHLD, 0);
  write(report[1], "p", 1);
  char order[2] = { 0 };
  read(report[0], order, 1);
  read(report[0], order + 1, 1);
  printf("vfork order %.2s\n", order);
  reap(made);

  pid_t given = 0;
  made = clone(child, top, CLONE_PARENT_SETTID | SIGCHLD, "tid", &given);
  reap(made);
  printf("parent tid %d\n", given == made);

  made = clone(0, top, SIGCHLD, 0);
  printf("no function: %s\n", made < 0 ? errname(errno) : "made");
  made = clone(child, 0, SIGCHLD, 0);
  printf("no stack: %s\n", made < 0 ? errname(errno) : "made");
  return 0;
}
