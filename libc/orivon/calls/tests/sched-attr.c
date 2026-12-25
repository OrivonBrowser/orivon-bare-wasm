// sched_getattr and sched_setattr, as a program that brings its own structure asks them.
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/syscall.h>
#include <unistd.h>

struct attr {
  uint32_t size, policy;
  uint64_t flags;
  int32_t nice;
  uint32_t priority;
  uint64_t runtime, deadline, period;
};

static long get(int pid, void *at, unsigned size, unsigned flags) {
  errno = 0;
  return syscall(SYS_sched_getattr, pid, at, size, flags);
}
static long set(int pid, void *at, unsigned flags) {
  errno = 0;
  return syscall(SYS_sched_setattr, pid, at, flags);
}
static const char *name(void) { return errno == EINVAL ? "EINVAL" : errno == ESRCH ? "ESRCH" : errno == EPERM ? "EPERM" : errno == E2BIG ? "E2BIG" : errno ? "other" : "none"; }

static void say(const char *what, long r) { printf("%s %ld %s\n", what, r, name()); }

int main(void) {
  struct attr a;
  memset(&a, 0xff, sizeof a);
  long r = get(0, &a, sizeof a, 0);
  printf("get %ld: size %d policy %u nice %d priority %u flags %d\n", r, a.size >= 48, a.policy, a.nice, a.priority, (int)a.flags);
  say("small", get(0, &a, 47, 0));
  say("flags", get(0, &a, sizeof a, 1));
  say("null", get(0, 0, sizeof a, 0));
  say("nobody", get(999999, &a, sizeof a, 0));

  memset(&a, 0, sizeof a);
  a.size = sizeof a;
  a.nice = 5;
  say("set nice", set(0, &a, 0));
  memset(&a, 0, sizeof a);
  r = get(getpid(), &a, sizeof a, 0);
  printf("read back %ld: nice %d\n", r, a.nice);
  a.policy = 3; /* SCHED_BATCH */
  a.size = 0;
  say("set batch", set(0, &a, 0));
  get(0, &a, sizeof a, 0);
  printf("policy %u nice %d\n", a.policy, a.nice);
  a.priority = 1;
  say("priority on batch", set(0, &a, 0));
  a.priority = 0;
  a.policy = 77;
  say("no such policy", set(0, &a, 0));
  a.policy = 3;
  a.size = 12;
  say("size 12", set(0, &a, 0));
  a.size = sizeof a;
  say("set flags", set(0, &a, 1));
  say("set null", set(0, 0, 0));
  a.nice = -5;
  a.policy = 0;
  say("lower nice", set(0, &a, 0));
  return 0;
}
