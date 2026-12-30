// A program's working folder is the folder, not its name: it may be renamed, or a folder above it, and relative names go on working.
// build: fork
// covers: f:open f:rename f:rmdir f:stat f:unlink
#define _GNU_SOURCE
#include "errname.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static const char *err(long result) { return result < 0 ? errname(errno) : "ok"; }

static void where(const char *label) {
  char buf[256];
  char *at = getcwd(buf, sizeof buf);
  printf("%s: %s\n", label, at ? at + strlen("/tmp/cwd-renamed") : errname(errno));
}

static void relative(const char *label) {
  struct stat st;
  int fd = open("new", O_CREAT | O_WRONLY, 0600);
  printf("%s: create %s, stat %s", label, err(fd), err(stat("made", &st)));
  if (fd >= 0) close(fd);
  printf(", up %s", err(stat("..", &st)));
  printf(", unlink %s\n", err(unlink("new")));
}

int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  system("rm -rf /tmp/cwd-renamed");
  unlink("/tmp/cwd-renamed/a/b/made");
  mkdir("/tmp/cwd-renamed", 0700);
  mkdir("/tmp/cwd-renamed/a", 0700);
  mkdir("/tmp/cwd-renamed/a/b", 0700);
  close(open("/tmp/cwd-renamed/a/b/made", O_CREAT | O_WRONLY, 0600));
  chdir("/tmp/cwd-renamed/a/b");

  printf("rename itself %s\n", err(rename("/tmp/cwd-renamed/a/b", "/tmp/cwd-renamed/a/c")));
  where("cwd");
  relative("after its own");
  printf("rename the parent %s\n", err(rename("/tmp/cwd-renamed/a", "/tmp/cwd-renamed/z")));
  where("cwd");
  relative("after its parent's");
  printf("rename by relative name %s\n", err(rename("../c", "../d")));
  where("cwd");

  pid_t child = fork();
  if (child == 0) {
    where("child");
    relative("child");
    printf("child renames %s\n", err(rename("/tmp/cwd-renamed/z", "/tmp/cwd-renamed/y")));
    exit(0);
  }
  waitpid(child, 0, 0);
  where("parent after the child's rename");
  relative("parent");

  // Another folder now takes the old name: it is not the working folder.
  mkdir("/tmp/cwd-renamed/z", 0700);
  where("cwd with the old name taken");

  unlink("made");
  printf("remove it %s\n", err(rmdir("/tmp/cwd-renamed/y/d")));
  printf("create in a removed folder %s\n", err(open("gone", O_CREAT | O_WRONLY, 0600)));
  where("cwd");
  return 0;
}
