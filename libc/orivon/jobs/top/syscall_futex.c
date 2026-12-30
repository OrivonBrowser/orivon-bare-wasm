// SYS_futex, on the same wait queue the library's own locks sleep on: a wait here is woken by their wake, and a wake
// here reaches them.
#define _GNU_SOURCE
#include <errno.h>
#include <limits.h>
#include <linux/futex.h>
#include <stdint.h>
#include <time.h>
#include <wasi/api.h>
#include <orivon_address.h>
#include "orivon_signals.h"
#include "pthread_impl.h"
#include "syscall_table.h"
#undef syscall

static int fault(const void *address) {
  uintptr_t at = (uintptr_t)address;
  if (at % 4) return EINVAL;
  if (__orivon_bad(address, 4)) return EFAULT;
  return 0;
}

static long fail(int error) {
  errno = error;
  return -1;
}

static int load(const int *word) {
  return __atomic_load_n(word, __ATOMIC_SEQ_CST);
}

static int swap(int *word, int *expected, int next) {
  return __atomic_compare_exchange_n(word, expected, next, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}

// At least one, as Linux does when asked for none.
static long wake(int *word, unsigned count) {
  return __builtin_wasm_memory_atomic_notify(word, (int)count < 1 ? 1 : count);
}

static long long nanoseconds(long long seconds, long nsec) {
  if (seconds >= LLONG_MAX / 1000000000 - 1) return LLONG_MAX;
  return seconds * 1000000000 + nsec;
}

// How long is left until `at` on `clock`, or -1 for a time that cannot be read.
static long long until(const struct timespec *at, int clock) {
  struct timespec now;
  if (clock_gettime(clock, &now)) return -1;
  long long left = nanoseconds(at->tv_sec, at->tv_nsec);
  if (left != LLONG_MAX) left -= nanoseconds(now.tv_sec, now.tv_nsec);
  return left < 0 ? 0 : left;
}

// 0 when woken, else the errno. `left` below 0 waits for ever. A handler without SA_RESTART that ran in the wait ends it with
// EINTR; after another the wait answers as if woken, which the call allows.
static int sleep_on(int *word, int value, long long left) {
  if (load(word) != value) return EAGAIN;
  __wasi_option_timestamp_t timeout;
  __wasi_bool_t woken = __WASI_BOOL_FALSE;
  timeout.tag = left < 0 ? __WASI_OPTION_NONE : __WASI_OPTION_SOME;
  timeout.u.some = left < 0 ? 0 : (uint64_t)left;
  int before = __sig_caught, interrupting = __orivon_interrupted();
  if (__wasi_futex_wait((uint32_t *)word, value, &timeout, &woken)) return EFAULT;
  if (__sig_caught != before && __orivon_interrupted() != interrupting) return EINTR;
  return woken ? 0 : ETIMEDOUT;
}

// A priority-inheritance lock: the word holds the owner's thread id. Nothing here has priorities to hand on.
static long lock(int *word, const struct timespec *at, int trying) {
  int self = __pthread_self()->tid, seen = load(word), waited = 0;
  for (;;) {
    if (!(seen & FUTEX_TID_MASK)) {
      if (swap(word, &seen, self | (seen & FUTEX_OWNER_DIED) | waited)) return 0;
      continue;
    }
    if ((seen & FUTEX_TID_MASK) == self) return fail(EDEADLK);
    if (trying) return fail(EAGAIN);
    if (!(seen & FUTEX_WAITERS) && !swap(word, &seen, seen | FUTEX_WAITERS)) continue;
    long long left = -1;
    if (at && (left = until(at, CLOCK_REALTIME)) < 0) return fail(EINVAL);
    if (sleep_on(word, seen | FUTEX_WAITERS, left) == ETIMEDOUT) return fail(ETIMEDOUT);
    waited = FUTEX_WAITERS;
    seen = load(word);
  }
}

static long unlock(int *word) {
  int seen = load(word);
  if ((seen & FUTEX_TID_MASK) != __pthread_self()->tid) return fail(EPERM);
  if (__atomic_exchange_n(word, 0, __ATOMIC_SEQ_CST) & FUTEX_WAITERS) wake(word, 1);
  return 0;
}

// FUTEX_WAKE_OP: changes the second word and wakes on it too when what it held passes the comparison.
static long wake_op(int *word, unsigned count, unsigned count2, int *other, unsigned code) {
  int op = code >> 28 & 7, comparison = code >> 24 & 15;
  int argument = (int)(code << 8) >> 20, against = (int)(code << 20) >> 20;
  if (code & 0x80000000u) argument = 1u << (argument & 31);
  if (op > 4 || comparison > 5) return fail(ENOSYS);
  int old = load(other), next;
  do {
    next = op == 0 ? argument : op == 1 ? old + argument : op == 2 ? old | argument : op == 3 ? old & ~argument : old ^ argument;
  } while (!swap(other, &old, next));
  long woken = wake(word, count);
  int passed = comparison == 0 ? old == against : comparison == 1 ? old != against : comparison == 2 ? old < against
    : comparison == 3 ? old <= against : comparison == 4 ? old > against : old >= against;
  return woken + (passed ? wake(other, count2) : 0);
}

// Waiters cannot be moved from one word to another, so those that would move are woken: they look again and sleep where
// their own loop says.
static long requeue(int *word, int count, int moved) {
  if (count < 0 || moved < 0) return fail(EINVAL);
  if (!moved) return count ? wake(word, count) : 0;
  long woken = __builtin_wasm_memory_atomic_notify(word, -1);
  long most = count > INT_MAX - moved ? INT_MAX : count + moved;
  return woken < most ? woken : most;
}

hidden long __orivon_sys_futex(va_list *ap) {
  int *word = NEXT(int *);
  int op = NEXT(int), command = op & FUTEX_CMD_MASK;
  unsigned value = NEXT(unsigned);
  int realtime = op & FUTEX_CLOCK_REALTIME, error;
  if (realtime && command != FUTEX_WAIT_BITSET && command != FUTEX_WAIT && command != FUTEX_LOCK_PI2) return fail(ENOSYS);
  if ((error = fault(word))) return fail(error);
  switch (command) {
    case FUTEX_WAKE:
      return wake(word, value);
    case FUTEX_WAIT:
    case FUTEX_WAIT_BITSET: {
      const struct timespec *time = NEXT(const struct timespec *);
      long long left = -1;
      if (time && __orivon_bad(time, sizeof *time)) return fail(EFAULT);
      if (time && (time->tv_sec < 0 || (unsigned long)time->tv_nsec >= 1000000000)) return fail(EINVAL);
      if (command == FUTEX_WAIT_BITSET) {
        NEXT(int *);
        if (!NEXT(unsigned)) return fail(EINVAL);
        if (time && (left = until(time, realtime ? CLOCK_REALTIME : CLOCK_MONOTONIC)) < 0) return fail(EINVAL);
      } else if (time) {
        left = nanoseconds(time->tv_sec, time->tv_nsec);
      }
      error = sleep_on(word, (int)value, left);
      return error ? fail(error) : 0;
    }
    case FUTEX_WAKE_BITSET: {
      NEXT(void *);
      NEXT(void *);
      unsigned bits = NEXT(unsigned);
      if (!bits) return fail(EINVAL);
      if (bits == FUTEX_BITSET_MATCH_ANY) return wake(word, value);
      // Whose bits a sleeper gave is not kept: all are woken, so that the one meant is among them.
      long woken = __builtin_wasm_memory_atomic_notify(word, -1);
      return woken < (long)value ? woken : (long)value;
    }
    case FUTEX_REQUEUE:
    case FUTEX_CMP_REQUEUE:
    case FUTEX_WAKE_OP: {
      int second = (int)NEXT(unsigned);
      int *other = NEXT(int *);
      if ((error = fault(other))) return fail(error);
      if (command == FUTEX_REQUEUE) return requeue(word, (int)value, second);
      unsigned third = NEXT(unsigned);
      if (command == FUTEX_WAKE_OP) return wake_op(word, value, second, other, third);
      if (load(word) != (int)third) return fail(EAGAIN);
      return requeue(word, (int)value, second);
    }
    case FUTEX_LOCK_PI:
    case FUTEX_LOCK_PI2: {
      const struct timespec *time = NEXT(const struct timespec *);
      if (time && __orivon_bad(time, sizeof *time)) return fail(EFAULT);
      return lock(word, time, 0);
    }
    case FUTEX_TRYLOCK_PI:
      return lock(word, 0, 1);
    case FUTEX_UNLOCK_PI:
      return unlock(word);
  }
  return fail(ENOSYS);
}
