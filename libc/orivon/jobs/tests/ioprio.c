// The I/O priority class and value: what was set is read back, and what an ordinary user may not set is refused.
// build: fork
// needs: ioprio
#define _GNU_SOURCE
#include "errname.h"
#include <stdio.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

#define VALUE(class, data) ((class) << 13 | (data))

static void get(const char *label, int which, int who) {
  long got = syscall(SYS_ioprio_get, which, who);
  if (got < 0) printf("%s: %s\n", label, errname(errno));
  else printf("%s: class %ld data %ld\n", label, got >> 13, got & 0x1fff);
}

static void set(const char *label, int which, int who, int value) {
  printf("%s: %s\n", label, syscall(SYS_ioprio_set, which, who, value) ? errname(errno) : "ok");
}

int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  get("at start", 1, 0);
  get("of the group", 2, 0);
  set("best effort 3", 1, 0, VALUE(2, 3));
  get("then", 1, 0);
  set("idle", 1, 0, VALUE(3, 0));
  get("then", 1, 0);
  set("real time", 1, 0, VALUE(1, 0));
  get("then", 1, 0);
  set("none, with data", 1, 0, VALUE(0, 1));
  set("none", 1, 0, VALUE(0, 0));
  get("then", 1, 0);
  set("a class there is not", 1, 0, VALUE(7, 0));
  set("which there is not", 9, 0, VALUE(2, 0));
  get("which there is not", 0, 0);
  get("nobody", 1, 999999);
  set("best effort 6", 1, 0, VALUE(2, 6));
  if (fork() == 0) {
    get("child", 1, 0);
    set("child's own", 1, 0, VALUE(2, 1));
    get("child by number", 1, getpid());
    _exit(0);
  }
  wait(0);
  get("parent still", 1, 0);
  return 0;
}
