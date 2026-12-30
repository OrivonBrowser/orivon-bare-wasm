// build: fork
// Limits that act (open files, file size, processor time), and what a process is told it used.
// covers: f:times
#define _GNU_SOURCE
#include "errname.h"
#include <fcntl.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/times.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define SHOW(what, call) do { errno = 0; long r = (call); printf("%s: %ld %s\n", what, r, errname(r < 0 ? errno : 0)); } while (0)

static volatile int too_big;
static void on_xfsz(int sig) { too_big++; }
static void on_xcpu(int sig) { printf("out of processor time\n"); _exit(5); }

int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  struct rlimit limit, small;
  SHOW("nofile", getrlimit(RLIMIT_NOFILE, &limit));
  printf("has room: %d\n", limit.rlim_cur >= 256 && limit.rlim_max >= limit.rlim_cur);
  small = limit;
  small.rlim_cur = 8;
  SHOW("lower", setrlimit(RLIMIT_NOFILE, &small));
  // The highest number, not how many: the folders a program starts with may hold numbers of their own.
  int fd_last = -1;
  for (int got; (got = dup(1)) >= 0;) fd_last = got;
  printf("then: up to %d, %s\n", fd_last, errname(errno));
  SHOW("dup2 past it", dup2(1, 20));
  SHOW("dupfd past it", fcntl(1, F_DUPFD, 20));
  SHOW("raise again", setrlimit(RLIMIT_NOFILE, &limit));
  for (int fd = 3; fd < 9; fd++) close(fd);
  small.rlim_cur = 2; small.rlim_max = 1;
  SHOW("soft above hard", setrlimit(RLIMIT_NOFILE, &small));
  struct rlimit core = { 0, 0 };
  SHOW("core", setrlimit(RLIMIT_CORE, &core));
  core.rlim_max = 100;
  SHOW("raise a ceiling", setrlimit(RLIMIT_CORE, &core));
  SHOW("bad resource", getrlimit(99, &limit));
  SHOW("prlimit self", prlimit(0, RLIMIT_STACK, 0, &limit));
  SHOW("prlimit nobody", prlimit(999999, RLIMIT_STACK, 0, &limit));

  // stdout may be a file too, so nothing is printed while the limit is low.
  int fd = open("big", O_CREAT | O_WRONLY | O_TRUNC, 0600);
  struct rlimit size = { 10, RLIM_INFINITY }, unlimited = { RLIM_INFINITY, RLIM_INFINITY };
  signal(SIGXFSZ, on_xfsz);
  int set = setrlimit(RLIMIT_FSIZE, &size);
  long across = write(fd, "0123456789abcdef", 16);
  long past = write(fd, "x", 1);
  int past_errno = errno;
  int longer = ftruncate(fd, 100);
  int longer_errno = errno;
  int shorter = ftruncate(fd, 4);
  pid_t child = fork();
  if (child == 0) {
    getrlimit(RLIMIT_FSIZE, &limit);
    _exit(limit.rlim_cur == 10 ? 7 : 8);
  }
  int status;
  waitpid(child, &status, 0);
  setrlimit(RLIMIT_FSIZE, &unlimited);
  close(fd);
  printf("file size: %d\n", set);
  printf("write across: %ld\n", across);
  printf("write past: %ld %s\n", past, errname(past_errno));
  printf("signalled: %d\n", too_big);
  printf("truncate past: %d %s\n", longer, errname(longer_errno));
  printf("truncate within: %d\n", shorter);
  printf("kept by a child: %d\n", WEXITSTATUS(status) == 7);

  child = fork();
  if (child == 0) {
    signal(SIGXCPU, on_xcpu);
    struct rlimit cpu = { 1, 3 };
    setrlimit(RLIMIT_CPU, &cpu);
    volatile double sink = 0;
    for (long i = 0;; i++) { sink += i; if (i % 2000000 == 0) getpid(), sched_yield(); }
  }
  waitpid(child, &status, 0);
  printf("child ended: %d\n", WEXITSTATUS(status));

  struct rusage usage;
  SHOW("rusage self", getrusage(RUSAGE_SELF, &usage));
  printf("has memory: %d\n", usage.ru_maxrss > 100);
  SHOW("rusage children", getrusage(RUSAGE_CHILDREN, &usage));
  printf("children used time: %d\n", usage.ru_utime.tv_sec * 1000000 + usage.ru_utime.tv_usec + usage.ru_stime.tv_sec * 1000000 + usage.ru_stime.tv_usec > 500000);
  struct tms spent;
  printf("times answers: %d\n", times(&spent) != (clock_t)-1);
  printf("children in times: %d\n", spent.tms_cutime + spent.tms_cstime > 30);
  return 0;
}
