// Priority and processor choice: kept, read back and inherited; an ordinary user cannot raise priority.
// build: fork
// needs: nice
// covers: f:setpriority f:getpriority f:nice f:sched_getaffinity f:sched_setaffinity f:sched_getcpu
#include "common.h"
#include <pthread.h>
#include <sched.h>
#include <sys/resource.h>

static void *thread(void *a) {
  (void)a;
  printf("thread starts at %d\n", getpriority(PRIO_PROCESS, 0));
  return 0;
}
int main(void) {
  errno = 0; SAY("at first", getpriority(PRIO_PROCESS, 0));
  SAY("set 3", setpriority(PRIO_PROCESS, 0, 3));
  SAY("get 3", getpriority(PRIO_PROCESS, 0));
  SAY("by own pid", getpriority(PRIO_PROCESS, getpid()));
  SAY("lower the number", setpriority(PRIO_PROCESS, 0, 1));
  SAY("still", getpriority(PRIO_PROCESS, 0));
  SAY("nice 2", nice(2));
  SAY("nice 0", nice(0));
  SAY("nice back", nice(-1));
  SAY("group get", getpriority(PRIO_PGRP, 0) <= 5);
  SAY("user get", getpriority(PRIO_USER, 0) <= 5);
  SAY("bad which get", getpriority(9, 0));
  SAY("bad which set", setpriority(9, 0, 1));
  SAY("nobody get", getpriority(PRIO_PROCESS, 999999));
  SAY("nobody set", setpriority(PRIO_PROCESS, 999999, 1));
  { pthread_t t; pthread_create(&t, 0, thread, 0); pthread_join(t, 0); }
  { pid_t c = fork(); if (c == 0) { printf("child starts at %d\n", getpriority(PRIO_PROCESS, 0)); setpriority(PRIO_PROCESS, 0, 9); fflush(stdout); _exit(0); } await("child", c); }
  SAY("mine stays", getpriority(PRIO_PROCESS, 0));
  { int p[2]; if (pipe(p)) return 1; fflush(stdout); pid_t c = fork(); if (c == 0) { close(p[1]); char b; if (read(p[0], &b, 1) < 0) {} printf("child sees what was set on it %d\n", getpriority(PRIO_PROCESS, 0)); fflush(stdout); _exit(0); }
    SAY("set on the child", setpriority(PRIO_PROCESS, c, 11)); SAY("get of the child", getpriority(PRIO_PROCESS, c)); close(p[0]); close(p[1]); await("child", c); }
  SAY("clamped", setpriority(PRIO_PROCESS, 0, 100));
  SAY("at the end", getpriority(PRIO_PROCESS, 0));
  SAY("nice past", nice(100));

  cpu_set_t all, one, got;
  CPU_ZERO(&got);
  SAY("getaffinity", sched_getaffinity(0, sizeof all, &all));
  int n = CPU_COUNT(&all);
  printf("processors: some %d, matches sysconf %d\n", n > 0, n == sysconf(_SC_NPROCESSORS_ONLN));
  int c = sched_getcpu();
  printf("cpu in range %d\n", c >= 0 && c < sysconf(_SC_NPROCESSORS_CONF));
  int first = 0; while (first < CPU_SETSIZE && !CPU_ISSET(first, &all)) first++;
  CPU_ZERO(&one); CPU_SET(first, &one);
  SAY("set one", sched_setaffinity(0, sizeof one, &one));
  SAY("get", sched_getaffinity(0, sizeof got, &got));
  printf("kept: count %d equal %d\n", CPU_COUNT(&got), CPU_EQUAL(&got, &one));
  { pid_t k = fork(); if (k == 0) { cpu_set_t s; sched_getaffinity(0, sizeof s, &s); printf("child keeps one %d\n", CPU_EQUAL(&s, &one)); fflush(stdout); _exit(0); } await("child", k); }
  CPU_ZERO(&one);
  SAY("set none", sched_setaffinity(0, sizeof one, &one));
  CPU_SET(CPU_SETSIZE - 1, &one);
  SAY("set a processor there is not", sched_setaffinity(0, sizeof one, &one));
  SAY("set NULL", sched_setaffinity(0, sizeof one, 0));
  SAY("get NULL", sched_getaffinity(0, sizeof one, 0));
  SAY("get too small", sched_getaffinity(0, 1, &got));
  SAY("set nobody", sched_setaffinity(999999, sizeof all, &all));
  SAY("get nobody", sched_getaffinity(999999, sizeof got, &got));
  SAY("set all again", sched_setaffinity(getpid(), sizeof all, &all));
  sched_getaffinity(0, sizeof got, &got); printf("all again %d\n", CPU_COUNT(&got) == n);
  return 0;
}
