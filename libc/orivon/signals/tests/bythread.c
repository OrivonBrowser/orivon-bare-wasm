// rt_sigqueueinfo given a thread's number reaches that thread's process, and tgkill reaches the thread, from a child too.
// covers: f:getpid f:syscall
#define _GNU_SOURCE
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/syscall.h>
#include <unistd.h>

static volatile long tid;
static volatile int done, got;
static void caught(int signal) { got++; }
static void *other(void *unused) {
  tid = syscall(SYS_gettid);
  while (!done) usleep(1000);
  return 0;
}

int main(void) {
  signal(SIGUSR1, caught);
  pthread_t thread;
  pthread_create(&thread, 0, other, 0);
  while (!tid) usleep(1000);
  siginfo_t info;
  memset(&info, 0, sizeof info);
  info.si_signo = SIGUSR1;
  info.si_code = SI_QUEUE;
  info.si_pid = getpid();
  printf("rt_sigqueueinfo of a thread's number: %ld\n", syscall(SYS_rt_sigqueueinfo, (pid_t)tid, SIGUSR1, &info));
  usleep(50000);
  printf("delivered: %d\n", got > 0);
  printf("tgkill: %ld\n", syscall(SYS_tgkill, getpid(), (pid_t)tid, SIGUSR1));
  usleep(50000);
  printf("delivered: %d\n", got > 1);
  done = 1;
  pthread_join(thread, 0);
  return 0;
}
