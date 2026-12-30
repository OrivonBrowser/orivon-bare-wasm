// covers: f:pthread_create f:pthread_setschedparam f:pthread_attr_setschedpolicy f:pthread_attr_setinheritsched
// A thread asked for with a real-time priority is refused to an ordinary user, and no thread starts.
#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <string.h>

static int ran;
static void *body(void *unused) { __atomic_add_fetch(&ran, 1, __ATOMIC_SEQ_CST); return unused; }

static void try(const char *label, int policy, int priority, int explicitly) {
  pthread_attr_t attr;
  struct sched_param param = { .sched_priority = priority };
  pthread_attr_init(&attr);
  int a = pthread_attr_setschedpolicy(&attr, policy), b = pthread_attr_setschedparam(&attr, &param);
  if (explicitly) pthread_attr_setinheritsched(&attr, PTHREAD_EXPLICIT_SCHED);
  pthread_t thread;
  int before = ran;
  int error = pthread_create(&thread, &attr, body, 0);
  if (!error) pthread_join(thread, 0);
  printf("%s: set %d %d, create %s, ran %d\n", label, a, b, error ? strerror(error) : "0", ran - before);
  pthread_attr_destroy(&attr);
}

int main(void) {
  try("FIFO 1", SCHED_FIFO, 1, 1);
  try("RR 50", SCHED_RR, 50, 1);
  try("OTHER 0", SCHED_OTHER, 0, 1);
  try("FIFO inherited", SCHED_FIFO, 1, 0);
  struct sched_param one = { .sched_priority = 1 };
  printf("setschedparam: %s\n", strerror(pthread_setschedparam(pthread_self(), SCHED_FIFO, &one)));
  // A thread that was refused leaves the next one as any other.
  try("OTHER after", SCHED_OTHER, 0, 1);
  return 0;
}
