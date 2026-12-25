// clone: the forms that make a process, as fork and vfork do, started in a function of their own. Namespaces need a
// right, and what shares memory is pthread's.
#define _GNU_SOURCE
#include "orivon_any.h"
#include <errno.h>
#include <fcntl.h>
#include <sched.h>
#include <signal.h>
#include <stdarg.h>
#include <unistd.h>

int clone(int (*function)(void *), void *stack, int flags, void *argument, ...) {
  const int namespaces = CLONE_NEWNS | CLONE_NEWCGROUP | CLONE_NEWUTS | CLONE_NEWIPC | CLONE_NEWUSER | CLONE_NEWPID | CLONE_NEWNET;
  const int ids = CLONE_PARENT_SETTID | CLONE_CHILD_SETTID | CLONE_CHILD_CLEARTID;
  if (flags & namespaces) {
    errno = EPERM;
    return -1;
  }
  int shared = flags & ~(CSIGNAL | ids), ends = flags & CSIGNAL;
  // CLONE_VM with CLONE_VFORK is vfork's sharing: the parent is held while it lasts.
  if (!function || !stack || (ends && ends != SIGCHLD) || (shared && shared != CLONE_VFORK && shared != (CLONE_VM | CLONE_VFORK))) {
    errno = EINVAL;
    return -1;
  }
#ifdef __wasm_exception_handling__
  errno = ENOSYS;
  return -1;
#else
  pid_t *parent_id = 0, *child_id = 0;
  if (flags & ids) {
    va_list more;
    va_start(more, argument);
    parent_id = va_arg(more, pid_t *);
    (void)va_arg(more, void *);
    child_id = va_arg(more, pid_t *);
    va_end(more);
  }
  // Without shared memory the parent is held on a pipe, which the child's exec or end closes.
  int held[2] = { -1, -1 };
  if (shared == CLONE_VFORK && pipe2(held, O_CLOEXEC)) return -1;
  pid_t child = shared == (CLONE_VM | CLONE_VFORK) ? vfork() : fork();
  if (child == 0) {
    if (held[0] >= 0) close(held[0]);
    if (flags & CLONE_CHILD_SETTID) *child_id = getpid();
    _exit(ORIVON_CALL("ip", function, ((long long[]){ORIVON_WORD(argument)}), argument));
  }
  if (child > 0 && flags & CLONE_PARENT_SETTID) *parent_id = child;
  if (held[0] >= 0) {
    int error = errno;
    char byte;
    close(held[1]);
    while (child > 0 && read(held[0], &byte, 1) < 0 && errno == EINTR) {}
    close(held[0]);
    errno = error;
  }
  return child;
#endif
}
