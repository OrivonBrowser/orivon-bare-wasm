// The names of threads are kept by the host, so that one thread can name and read another.
#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <string.h>
#include "pthread_impl.h"
#include "syscall.h"

int pthread_getname_np(pthread_t thread, char *name, size_t size) {
  if (size < 16) return ERANGE;
  return -__syscall(10004, thread->tid, name);
}

// Nothing is bound to a processor by it: a thread starts where the process may run.
int pthread_attr_setaffinity_np(pthread_attr_t *attributes, size_t size, const struct cpu_set_t *set) {
  return 0;
}
