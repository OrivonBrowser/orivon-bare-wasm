// The ids, groups and mask of an ordinary user, and that a child starts with its parent's.
// build: fork
// covers: f:getegid f:geteuid f:getgid f:getgroups f:getresgid f:getresuid f:getuid f:umask
#define _GNU_SOURCE
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void) {
  uid_t r, e, s;
  gid_t gr, ge, gs;
  printf("not root: %d\n", getuid() != 0 && getgid() != 0);
  printf("effective is real: %d\n", geteuid() == getuid() && getegid() == getgid());
  printf("getresuid: %d\n", getresuid(&r, &e, &s) == 0 && r == getuid() && e == geteuid() && s == e);
  printf("getresgid: %d\n", getresgid(&gr, &ge, &gs) == 0 && gr == getgid() && ge == getegid() && gs == ge);
  int count = getgroups(0, NULL);
  gid_t *groups = malloc((count + 1) * sizeof(gid_t));
  printf("getgroups: %d\n", count >= 0 && getgroups(count, groups) == count);
  int own = 0;
  for (int i = 0; i < count; i++) own |= groups[i] == getgid();
  printf("own group among them: %d\n", own);
  errno = 0;
  int answer = getgroups(-1, groups);
  printf("getgroups of -1: %d %d\n", answer, errno == EINVAL);
  mode_t first = umask(027);
  printf("umask: %03o then %03o\n", (unsigned) first, (unsigned) umask(027));
  fflush(stdout);
  pid_t child = fork();
  if (child == 0) {
    printf("child: umask %03o, same user %d\n", (unsigned) umask(0), getuid() == r);
    exit(0);
  }
  waitpid(child, NULL, 0);
  printf("parent's mask kept: %03o\n", (unsigned) umask(022));
  return 0;
}
