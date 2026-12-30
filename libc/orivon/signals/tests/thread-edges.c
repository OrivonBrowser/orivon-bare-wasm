// Threads and signals at their edges: numbers out of range, a detached thread joined, a small stack, an inherited priority.
// covers: f:pthread_attr_setschedpolicy f:pthread_attr_setstacksize f:pthread_detach f:pthread_join f:pthread_kill f:pthread_mutex_unlock
// covers: f:pthread_mutexattr_setprotocol f:pthread_self
#include <errno.h>
#include <limits.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static void *run (void *arg)
{
  char local[8000];
  memset (local, 1, sizeof local);
  return (void *)(long)local[7999];
}

static void *stay (void *arg) { usleep (200000); return NULL; }

int main (void)
{
  int r = raise (10000);
  printf ("raise past the last %d %d\n", r != 0, errno == EINVAL);
  r = kill (getpid (), 10000);
  printf ("kill past the last %d %d\n", r, errno == EINVAL);
  printf ("pthread_kill past the last %d\n", pthread_kill (pthread_self (), 10000) == EINVAL);

  pthread_t thread;
  pthread_attr_t attr;
  pthread_attr_init (&attr);
  printf ("smallest stack %d\n", pthread_attr_setstacksize (&attr, PTHREAD_STACK_MIN));
  printf ("sixteen thousand %d\n", pthread_attr_setstacksize (&attr, 16384));
  printf ("too small %d\n", pthread_attr_setstacksize (&attr, 100) == EINVAL);
  void *out = NULL;
  r = pthread_create (&thread, &attr, run, NULL);
  if (!r) r = pthread_join (thread, &out);
  printf ("thread on it %d %ld\n", r, (long)out);

  pthread_create (&thread, NULL, stay, NULL);
  pthread_detach (thread);
  printf ("join a detached one %d\n", pthread_join (thread, NULL) == EINVAL);
  printf ("detach it again %d\n", pthread_detach (thread) == EINVAL);

  pthread_mutexattr_t mutex;
  pthread_mutexattr_init (&mutex);
  int protocol = -1;
  printf ("inherit %d", pthread_mutexattr_setprotocol (&mutex, PTHREAD_PRIO_INHERIT));
  pthread_mutexattr_getprotocol (&mutex, &protocol);
  printf (" kept %d\n", protocol == PTHREAD_PRIO_INHERIT);
  printf ("protect %d\n", pthread_mutexattr_setprotocol (&mutex, PTHREAD_PRIO_PROTECT));
  pthread_mutexattr_setprotocol (&mutex, PTHREAD_PRIO_INHERIT);
  printf ("unknown policy %d\n", pthread_attr_setschedpolicy (&attr, 33) == EINVAL);
  printf ("unknown protocol %d\n", pthread_mutexattr_setprotocol (&mutex, 17) == EINVAL);
  pthread_mutex_t m;
  pthread_mutex_init (&m, &mutex);
  r = pthread_mutex_lock (&m);
  printf ("locked %d %d\n", r, pthread_mutex_unlock (&m));
  return 0;
}
