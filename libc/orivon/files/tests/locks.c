// build: fork
// Record locks, lockf and flock between a program and its child: what databases and pid files do.
#define _GNU_SOURCE
#include "errname.h"
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <sys/file.h>
#include <sys/wait.h>
#include <unistd.h>

static const char *err(long result) { return result < 0 ? errname(errno) : "ok"; }

static int in_child(void (*what)(void)) {
  fflush(stdout);
  pid_t child = fork();
  if (child == 0) {
    what();
    fflush(stdout);
    _exit(0);
  }
  int status;
  waitpid(child, &status, 0);
  return status;
}

static void try_lockf(void) {
  int fd = open("locked", O_RDWR);
  int tried = lockf(fd, F_TLOCK, 10);
  printf("child lockf %s\n", err(tried));
  int tested = lockf(fd, F_TEST, 10);
  printf("child test %s\n", err(tested));
  lseek(fd, 20, SEEK_SET);
  printf("child beyond %s\n", err(lockf(fd, F_TLOCK, 10)));
  struct flock query = {.l_type = F_WRLCK, .l_whence = SEEK_SET};
  fcntl(fd, F_GETLK, &query);
  printf("held %d start %ld length %ld by parent %d\n", query.l_type == F_WRLCK, (long)query.l_start, (long)query.l_len, query.l_pid == getppid());
}

static void try_ofd(void) {
  int fd = open("locked", O_RDWR);
  struct flock lock = {.l_type = F_RDLCK, .l_whence = SEEK_SET, .l_start = 100, .l_len = 5};
  printf("child read lock %s\n", err(fcntl(fd, F_OFD_SETLK, &lock)));
  lock.l_type = F_WRLCK;
  printf("child write lock %s\n", err(fcntl(fd, F_OFD_SETLK, &lock)));
  printf("child flock %s\n", err(flock(fd, LOCK_EX | LOCK_NB)));
}

int main(void) {
  chdir("/tmp");
  int fd = open("locked", O_CREAT | O_TRUNC | O_RDWR, 0644);
  printf("lockf %s\n", err(lockf(fd, F_LOCK, 10)));
  in_child(try_lockf);
  printf("unlock %s\n", err(lockf(fd, F_ULOCK, 0)));
  struct flock lock = {.l_type = F_RDLCK, .l_whence = SEEK_SET, .l_start = 100, .l_len = 5};
  printf("read lock %s\n", err(fcntl(fd, F_SETLKW, &lock)));
  printf("flock %s\n", err(flock(fd, LOCK_SH)));
  in_child(try_ofd);
  printf("bad lockf %s\n", err(lockf(fd, 9, 1)));
  int ro = open("locked", O_RDONLY);
  printf("lockf read only %s\n", err(lockf(ro, F_TLOCK, 1)));
  close(ro);
  unlink("locked");
  return 0;
}
