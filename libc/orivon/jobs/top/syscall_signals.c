// syscall(2)'s signal calls. The library keeps handlers and masks, so each goes through its own function, with Linux's
// 64-bit signal set and its layout of struct sigaction made into the library's.
#define _GNU_SOURCE
#include <errno.h>
#include <signal.h>
#include <string.h>
#include <unistd.h>
#include "ksigaction.h"
#include "syscall.h"
#include "syscall_table.h"
#undef syscall

enum { SET_BYTES = 8 };

static const sigset_t *widen(const void *raw, sigset_t *set) {
  if (!raw) return 0;
  sigemptyset(set);
  memcpy(set, raw, SET_BYTES);
  return set;
}

static long fail(int error) {
  errno = error;
  return -1;
}

static long action(va_list *ap) {
  int signal = NEXT(int);
  const struct k_sigaction *next = NEXT(const struct k_sigaction *);
  struct k_sigaction *before = NEXT(struct k_sigaction *);
  if (NEXT(size_t) != SET_BYTES) return fail(EINVAL);
  struct sigaction set, old;
  if (next) {
    memset(&set, 0, sizeof set);
    set.sa_handler = next->handler;
    set.sa_flags = next->flags;
    memcpy(&set.sa_mask, next->mask, SET_BYTES);
  }
  if (sigaction(signal, next ? &set : 0, before ? &old : 0)) return -1;
  if (before) {
    before->handler = old.sa_handler;
    before->flags = old.sa_flags;
    before->restorer = 0;
    memcpy(before->mask, &old.sa_mask, SET_BYTES);
  }
  return 0;
}

static long mask(va_list *ap) {
  int how = NEXT(int);
  const void *next = NEXT(const void *);
  void *before = NEXT(void *);
  if (NEXT(size_t) != SET_BYTES) return fail(EINVAL);
  sigset_t set, old;
  int error = pthread_sigmask(how, widen(next, &set), &old);
  if (error) return fail(error);
  if (before) memcpy(before, &old, SET_BYTES);
  return 0;
}

hidden int __orivon_sys_signals(long number, va_list *ap, long *result) {
  sigset_t set;
  switch (number) {
    case SYS_kill: {
      pid_t pid = NEXT(pid_t);
      *result = kill(pid, NEXT(int));
      break;
    }
    case SYS_tkill: {
      pid_t tid = NEXT(pid_t);
      *result = tgkill(getpid(), tid, NEXT(int));
      break;
    }
    case SYS_tgkill: {
      pid_t pid = NEXT(pid_t), tid = NEXT(pid_t);
      *result = tgkill(pid, tid, NEXT(int));
      break;
    }
    case SYS_sigaltstack: {
      const stack_t *next = NEXT(const stack_t *);
      *result = sigaltstack(next, NEXT(stack_t *));
      break;
    }
    case SYS_rt_sigaction: *result = action(ap); break;
    case SYS_rt_sigprocmask: *result = mask(ap); break;
    case SYS_rt_sigsuspend: {
      const void *raw = NEXT(const void *);
      *result = NEXT(size_t) != SET_BYTES ? fail(EINVAL) : raw ? sigsuspend(widen(raw, &set)) : fail(EFAULT);
      break;
    }
    case SYS_rt_sigpending: {
      void *raw = NEXT(void *);
      if (NEXT(size_t) > SET_BYTES) *result = fail(EINVAL);
      else if (!(*result = sigpending(&set))) memcpy(raw, &set, SET_BYTES);
      break;
    }
    case SYS_rt_sigtimedwait: {
      const void *raw = NEXT(const void *);
      siginfo_t *info = NEXT(siginfo_t *);
      const struct timespec *timeout = NEXT(const struct timespec *);
      *result = NEXT(size_t) != SET_BYTES ? fail(EINVAL) : raw ? sigtimedwait(widen(raw, &set), info, timeout) : fail(EFAULT);
      break;
    }
    default:
      return 0;
  }
  return 1;
}
