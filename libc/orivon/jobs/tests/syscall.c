// build: fork
// syscall(2) by number: futex, ids, randomness, files, and the calls that have no function of their own.
// covers: f:geteuid f:getpid f:getppid f:getuid f:syscall
#define _GNU_SOURCE
#include "errname.h"
#include <fcntl.h>
#include <linux/futex.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define SHOW(what, call) do { errno = 0; long r = (call); printf("%s: %ld %s\n", what, r, errname(r < 0 ? errno : 0)); } while (0)

static int word, other;
static void *waker(void *unused) {
  usleep(100000);
  word = 1;
  syscall(SYS_futex, &word, FUTEX_WAKE_PRIVATE, 1, 0, 0, 0);
  return 0;
}

static volatile int heard;
static void on_usr1(int sig) { heard = sig; }

int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  printf("pid: %d\n", syscall(SYS_getpid) == getpid());
  printf("tid: %d\n", syscall(SYS_gettid) == getpid());
  printf("ppid: %d\n", syscall(SYS_getppid) == getppid());
  printf("uid: %d %d\n", syscall(SYS_getuid) == getuid(), syscall(SYS_geteuid) == geteuid());
  unsigned char random[16] = { 0 };
  SHOW("getrandom", syscall(SYS_getrandom, random, sizeof random, 0));

  SHOW("futex wrong value", syscall(SYS_futex, &word, FUTEX_WAIT_PRIVATE, 5, 0, 0, 0));
  struct timespec short_time = { 0, 20000000 };
  SHOW("futex timeout", syscall(SYS_futex, &word, FUTEX_WAIT_PRIVATE, 0, &short_time, 0, 0));
  struct timespec past;
  clock_gettime(CLOCK_MONOTONIC, &past);
  SHOW("futex until now", syscall(SYS_futex, &word, FUTEX_WAIT_BITSET_PRIVATE, 0, &past, 0, ~0));
  SHOW("futex wake nobody", syscall(SYS_futex, &word, FUTEX_WAKE_PRIVATE, 1, 0, 0, 0));
  SHOW("futex requeue nobody", syscall(SYS_futex, &word, FUTEX_REQUEUE_PRIVATE, 1, 1, &other, 0));
  pthread_t thread;
  pthread_create(&thread, 0, waker, 0);
  while (!__atomic_load_n(&word, __ATOMIC_SEQ_CST)) syscall(SYS_futex, &word, FUTEX_WAIT_PRIVATE, 0, 0, 0, 0);
  pthread_join(thread, 0);
  printf("woken: %d\n", word);

  signal(SIGUSR1, on_usr1);
  SHOW("tgkill", syscall(SYS_tgkill, getpid(), syscall(SYS_gettid), SIGUSR1));
  printf("heard: %d\n", heard == SIGUSR1);
  heard = 0;
  SHOW("kill", syscall(SYS_kill, getpid(), SIGUSR1));
  usleep(10000);
  printf("heard: %d\n", heard == SIGUSR1);

  int fd = syscall(SYS_openat, AT_FDCWD, "made", O_CREAT | O_RDWR | O_TRUNC, 0600);
  printf("openat: %d\n", fd >= 0);
  SHOW("write", syscall(SYS_write, fd, "hello", 5));
  SHOW("lseek", syscall(SYS_lseek, fd, (off_t)1, SEEK_SET));
  char text[8] = "";
  SHOW("read", syscall(SYS_read, fd, text, 3));
  printf("text: %s\n", text);
  SHOW("pread", syscall(SYS_pread64, fd, text, 2, (off_t)0));
  SHOW("ftruncate", syscall(SYS_ftruncate, fd, (off_t)2));
  SHOW("fsync", syscall(SYS_fsync, fd));
  SHOW("dup3", syscall(SYS_dup3, fd, 9, 0));
  SHOW("close", syscall(SYS_close, fd));
  SHOW("close again", syscall(SYS_close, fd));
  SHOW("mkdirat", syscall(SYS_mkdirat, AT_FDCWD, "folder", 0700));
  SHOW("renameat2", syscall(SYS_renameat2, AT_FDCWD, "made", AT_FDCWD, "folder/made", 0));
  SHOW("faccessat", syscall(SYS_faccessat, AT_FDCWD, "folder/made", F_OK));
  SHOW("unlinkat", syscall(SYS_unlinkat, AT_FDCWD, "folder/made", 0));
  SHOW("rmdir", syscall(SYS_unlinkat, AT_FDCWD, "folder", AT_REMOVEDIR));
  char where[256];
  printf("getcwd: %d\n", syscall(SYS_getcwd, where, sizeof where) > 0);
  int pipes[2];
  SHOW("pipe2", syscall(SYS_pipe2, pipes, 0));
  SHOW("close_range", syscall(SYS_close_range, pipes[0], ~0U, 0));
  SHOW("closed", syscall(SYS_close, pipes[1]));
  SHOW("close_range backwards", close_range(5, 4, 0));
  SHOW("nanosleep", syscall(SYS_nanosleep, &short_time, 0));
  SHOW("sched_yield", syscall(SYS_sched_yield));
  SHOW("getpgid", syscall(SYS_getpgid, 0) == getpgrp() ? 0 : -1);
  SHOW("membarrier query is an answer", syscall(SYS_membarrier, 0, 0) >= 0 ? 0 : -1);
  SHOW("unknown", syscall(100000));
  pid_t child = fork();
  if (child == 0) syscall(SYS_exit_group, 4);
  int status;
  SHOW("wait4", syscall(SYS_wait4, child, &status, 0, 0) == child ? 0 : -1);
  printf("status: %d\n", WEXITSTATUS(status));
  return 0;
}
