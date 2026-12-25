// build: fork
// prctl, the priority calls, scheduling and processors, as an ordinary user sees them.
// needs: nice
#define _GNU_SOURCE
#include "errname.h"
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

#define SHOW(what, call) do { errno = 0; long r = (call); printf("%s: %ld %s\n", what, r, errname(r < 0 ? errno : 0)); } while (0)

static void on_usr1(int sig) { printf("told the parent died\n"); _exit(0); }

static void *named(void *unused) {
  char name[16];
  pthread_getname_np(pthread_self(), name, sizeof name);
  printf("a thread starts with the name: %s\n", name);
  pthread_setname_np(pthread_self(), "worker");
  pthread_getname_np(pthread_self(), name, sizeof name);
  printf("and keeps its own: %s\n", name);
  return 0;
}

int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  char name[16] = "";
  SHOW("set name", prctl(PR_SET_NAME, "a-long-name-of-twenty"));
  SHOW("get name", prctl(PR_GET_NAME, name));
  printf("name: %s\n", name);
  pthread_t thread;
  pthread_create(&thread, 0, named, 0);
  pthread_join(thread, 0);
  SHOW("too long", -pthread_setname_np(pthread_self(), "0123456789abcdef") < 0 ? 0 : 1);
  SHOW("dumpable", prctl(PR_GET_DUMPABLE));
  SHOW("set dumpable 0", prctl(PR_SET_DUMPABLE, 0));
  SHOW("dumpable", prctl(PR_GET_DUMPABLE));
  SHOW("no new privs", prctl(PR_GET_NO_NEW_PRIVS, 0, 0, 0, 0));
  SHOW("set no new privs", prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0));
  SHOW("no new privs", prctl(PR_GET_NO_NEW_PRIVS, 0, 0, 0, 0));
  SHOW("capability 0 in the set", prctl(PR_CAPBSET_READ, 0));
  SHOW("capability 999", prctl(PR_CAPBSET_READ, 999));
  SHOW("unknown option", prctl(123456));
  int signal_number = -1;
  SHOW("death signal", prctl(PR_GET_PDEATHSIG, &signal_number));
  printf("is: %d\n", signal_number);

  // A child hears of its parent's end, and a subreaper adopts what is left over.
  int ready[2], done[2];
  pipe(ready);
  pipe(done);
  SHOW("subreaper", prctl(PR_SET_CHILD_SUBREAPER, 1));
  pid_t middle = fork();
  if (middle == 0) {
    pid_t leaf = fork();
    if (leaf == 0) {
      signal(SIGUSR1, on_usr1);
      prctl(PR_SET_PDEATHSIG, SIGUSR1);
      write(ready[1], "x", 1);
      for (;;) pause();
    }
    char byte;
    read(ready[0], &byte, 1);
    _exit(0);
  }
  int status, adopted = 0;
  while (wait(&status) > 0) adopted++;
  printf("waited for: %d\n", adopted);

  errno = 0;
  int nice_value = getpriority(PRIO_PROCESS, 0);
  printf("priority: %d %s\n", nice_value, errname(errno));
  SHOW("lower", setpriority(PRIO_PROCESS, 0, 5));
  printf("priority: %d\n", getpriority(PRIO_PROCESS, 0));
  SHOW("raise", setpriority(PRIO_PROCESS, 0, 0));
  errno = 0;
  int result = nice(2);
  printf("nice: %d %s\n", result, errname(result < 0 ? errno : 0));
  SHOW("nice back", nice(-3));
  SHOW("no such process", setpriority(PRIO_PROCESS, 999999, 1));
  SHOW("bad which", getpriority(9, 0));

  struct sched_param param = { 0 };
  SHOW("policy", sched_getscheduler(0));
  SHOW("batch", sched_setscheduler(0, SCHED_BATCH, &param));
  SHOW("policy", sched_getscheduler(0));
  param.sched_priority = 1;
  SHOW("real time", sched_setscheduler(0, SCHED_FIFO, &param));
  SHOW("priority on an ordinary policy", sched_setscheduler(0, SCHED_OTHER, &param));
  SHOW("bad policy", sched_setscheduler(0, 77, &param));
  SHOW("param", sched_getparam(0, &param));
  printf("priority: %d\n", param.sched_priority);
  SHOW("max fifo", sched_get_priority_max(SCHED_FIFO));
  SHOW("min other", sched_get_priority_min(SCHED_OTHER));
  SHOW("max bad", sched_get_priority_max(77));
  struct timespec slice;
  SHOW("interval", sched_rr_get_interval(0, &slice));
  SHOW("yield", sched_yield());

  cpu_set_t set, one;
  SHOW("affinity", sched_getaffinity(0, sizeof set, &set));
  printf("as many as sysconf: %d\n", CPU_COUNT(&set) == sysconf(_SC_NPROCESSORS_ONLN));
  CPU_ZERO(&one);
  SHOW("to none", sched_setaffinity(0, sizeof one, &one));
  CPU_SET(0, &one);
  SHOW("to the first", sched_setaffinity(0, sizeof one, &one));
  sched_getaffinity(0, sizeof set, &set);
  printf("now: %d %d\n", CPU_COUNT(&set), sched_getcpu());
  SHOW("thread affinity", pthread_getaffinity_np(pthread_self(), sizeof set, &set));
  printf("thread: %d\n", CPU_COUNT(&set));
  printf("gettid of the first thread: %d\n", gettid() == getpid());
  return 0;
}
