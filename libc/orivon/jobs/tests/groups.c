// build: fork
// Sessions and process groups: who may move where, and the errors programs check for.
// covers: f:getpgid f:getpgrp f:getpid f:getsid
#define _GNU_SOURCE
#include "errname.h"
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define SHOW(what, call) do { errno = 0; long r = (call); printf("%s: %s\n", what, r >= 0 ? "ok" : errname(errno)); } while (0)

static int child_of(void (*work)(void)) {
  int status = 0;
  pid_t pid = fork();
  if (pid == 0) { work(); fflush(stdout); _exit(0); }
  waitpid(pid, &status, 0);
  return status;
}

static void leader(void) {
  SHOW("setsid in a child", setsid());
  printf("leads its group and session: %d %d\n", getpgrp() == getpid(), getsid(0) == getpid());
  SHOW("setsid again", setsid());
  SHOW("setpgid of a session leader", setpgid(0, 0));
}

static void mover(void) {
  pid_t before = getpgrp();
  SHOW("own group", setpgid(0, 0));
  printf("moved: %d %d\n", getpgrp() == getpid(), before != getpid());
  SHOW("back", setpgid(0, before));
  SHOW("to a group that is not there", setpgid(0, 999999));
  SHOW("negative group", setpgid(0, -1));
  SHOW("another's process", setpgid(1, 0));
  SHOW("no such process", getpgid(999999));
}

static int wake[2];
static pid_t waiting_child(int execs) {
  pid_t pid = fork();
  if (pid == 0) {
    close(wake[1]);
    if (execs) {
      char number[12];
      snprintf(number, sizeof number, "%d", wake[0]);
      execl("/proc/self/exe", "groups", "wait", number, (char *)0);
      _exit(9);
    }
    char byte;
    read(wake[0], &byte, 1);
    _exit(0);
  }
  return pid;
}

int main(int argc, char **argv) {
  setvbuf(stdout, 0, _IOLBF, 0);
  if (argc > 2) { char byte; read(atoi(argv[2]), &byte, 1); return 0; }
  printf("getpgrp is getpgid(0): %d\n", getpgrp() == getpgid(0));
  printf("child stayed: %d\n", WEXITSTATUS(child_of(leader)));
  printf("child stayed: %d\n", WEXITSTATUS(child_of(mover)));

  pipe(wake);
  pid_t one = waiting_child(0);
  SHOW("parent moves its child", setpgid(one, one));
  printf("child's group is itself: %d\n", getpgid(one) == one);
  printf("child's session is ours: %d\n", getsid(one) == getsid(0));
  pid_t two = waiting_child(0);
  SHOW("second into the first's group", setpgid(two, one));
  SHOW("signal 0 to the group", kill(-one, 0));
  SHOW("killpg 0 to the group", killpg(one, 0));
  SHOW("kill the group", kill(-one, SIGTERM));
  int status;
  int ended = 0;
  while (ended < 2 && waitpid(-one, &status, 0) > 0) ended += WIFSIGNALED(status) && WTERMSIG(status) == SIGTERM;
  printf("both ended by it: %d\n", ended);
  SHOW("signal to the empty group", kill(-one, 0));
  SHOW("wait for the empty group", waitpid(-one, &status, 0));
  SHOW("wait with no children", wait(&status));

  pid_t ran = waiting_child(1);
  usleep(400000);
  SHOW("a child that ran exec", setpgid(ran, ran));
  close(wake[1]);
  waitpid(ran, &status, 0);
  SHOW("kill 0 of an ended child", kill(ran, 0));
  return 0;
}
