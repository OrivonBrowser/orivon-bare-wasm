// prlimit and membarrier over the host: musl's own sources need what only its Linux build defines.
#define _GNU_SOURCE
#include <sys/membarrier.h>
#include <sys/resource.h>
#include "syscall.h"

void __orivon_limits_changed(void);

int prlimit(pid_t pid, int resource, const struct rlimit *next, struct rlimit *old) {
  int r = syscall(SYS_prlimit64, pid, resource, next, old);
  if (next) __orivon_limits_changed();
  return r;
}

int membarrier(int command, int flags) {
  return syscall(SYS_membarrier, command, flags);
}
