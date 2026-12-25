// syscall(2)'s calls on processes, threads, users and clocks.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdint.h>
#include <sys/random.h>
#include <sys/resource.h>
#include <sys/time.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <wasi/api.h>
#include "libc.h"
#include "pthread_impl.h"
#include "syscall.h"
#include "syscall_table.h"
#undef syscall

static long fail(int error) {
  errno = error;
  return -1;
}

static long random_bytes(va_list *ap) {
  unsigned char *buffer = NEXT(unsigned char *);
  size_t length = NEXT(size_t);
  unsigned flags = NEXT(unsigned);
  // GRND_NONBLOCK 1, GRND_RANDOM 2, GRND_INSECURE 4, and the last two do not go together.
  if (flags & ~7u || (flags & 6) == 6) return fail(EINVAL);
  if (length && !buffer) return fail(EFAULT);
  if (length > 0x2000000) length = 0x2000000;
  if (length && __wasi_random_get(buffer, length)) return fail(EFAULT);
  return length;
}

// The forms that make a copy of the process, as fork does. A namespace needs a right, and a thread is pthread's.
static long clone_raw(va_list *ap) {
  unsigned long flags = NEXT(unsigned long);
  void *stack = NEXT(void *);
  const unsigned long namespaces = CLONE_NEWNS | CLONE_NEWCGROUP | CLONE_NEWUTS | CLONE_NEWIPC | CLONE_NEWUSER | CLONE_NEWPID | CLONE_NEWNET;
  if (flags & namespaces) return fail(EPERM);
  if (stack || (flags & CSIGNAL) != SIGCHLD || flags & ~(unsigned long)CSIGNAL) return fail(ENOSYS);
#ifdef __wasm_exception_handling__
  return fail(ENOSYS);
#else
  return fork();
#endif
}

static long ids(long number, va_list *ap) {
  switch (number) {
    case SYS_setuid: return setuid(NEXT(uid_t));
    case SYS_setgid: return setgid(NEXT(gid_t));
    case SYS_setreuid:
    case SYS_setregid: {
      uid_t real = NEXT(uid_t), effective = NEXT(uid_t);
      return number == SYS_setreuid ? setreuid(real, effective) : setregid(real, effective);
    }
    case SYS_setresuid:
    case SYS_setresgid: {
      uid_t real = NEXT(uid_t), effective = NEXT(uid_t), saved = NEXT(uid_t);
      return number == SYS_setresuid ? setresuid(real, effective, saved) : setresgid(real, effective, saved);
    }
    case SYS_getresuid:
    case SYS_getresgid: {
      uid_t *real = NEXT(uid_t *), *effective = NEXT(uid_t *), *saved = NEXT(uid_t *);
      return number == SYS_getresuid ? getresuid(real, effective, saved) : getresgid(real, effective, saved);
    }
    case SYS_getgroups: {
      int size = NEXT(int);
      return getgroups(size, NEXT(gid_t *));
    }
    default: {
      size_t size = NEXT(size_t);
      return setgroups(size, NEXT(const gid_t *));
    }
  }
}

static long clocks(long number, va_list *ap) {
  switch (number) {
    case SYS_nanosleep: {
      const struct timespec *time = NEXT(const struct timespec *);
      return nanosleep(time, NEXT(struct timespec *));
    }
    case SYS_clock_gettime: {
      clockid_t clock = NEXT(clockid_t);
      return clock_gettime(clock, NEXT(struct timespec *));
    }
    case SYS_clock_getres: {
      clockid_t clock = NEXT(clockid_t);
      return clock_getres(clock, NEXT(struct timespec *));
    }
    case SYS_clock_settime: {
      clockid_t clock = NEXT(clockid_t);
      return clock_settime(clock, NEXT(const struct timespec *));
    }
    case SYS_clock_nanosleep: {
      clockid_t clock = NEXT(clockid_t);
      int flags = NEXT(int);
      const struct timespec *time = NEXT(const struct timespec *);
      int error = clock_nanosleep(clock, flags, time, NEXT(struct timespec *));
      return error ? fail(error) : 0;
    }
    default: {
      struct timeval *time = NEXT(struct timeval *);
      return gettimeofday(time, NEXT(void *));
    }
  }
}

hidden int __orivon_sys_process(long number, va_list *ap, long *result) {
  switch (number) {
    case SYS_nanosleep: case SYS_clock_gettime: case SYS_clock_getres: case SYS_clock_settime:
    case SYS_clock_nanosleep: case SYS_gettimeofday:
      *result = clocks(number, ap);
      break;
    case SYS_setuid: case SYS_setgid: case SYS_setreuid: case SYS_setregid: case SYS_setresuid: case SYS_setresgid:
    case SYS_getresuid: case SYS_getresgid: case SYS_getgroups: case SYS_setgroups:
      *result = ids(number, ap);
      break;
    case SYS_getpid: *result = getpid(); break;
    case SYS_getppid: *result = getppid(); break;
    case SYS_getuid: *result = getuid(); break;
    case SYS_geteuid: *result = geteuid(); break;
    case SYS_getgid: *result = getgid(); break;
    case SYS_getegid: *result = getegid(); break;
    case SYS_setpgid: {
      pid_t pid = NEXT(pid_t);
      *result = setpgid(pid, NEXT(pid_t));
      break;
    }
    case SYS_getpgid: *result = getpgid(NEXT(pid_t)); break;
    case SYS_getsid: *result = getsid(NEXT(pid_t)); break;
    case SYS_setsid: *result = setsid(); break;
    case SYS_uname: *result = uname(NEXT(struct utsname *)); break;
    case SYS_getcpu: {
      unsigned *cpu = NEXT(unsigned *), *node = NEXT(unsigned *);
      int running = sched_getcpu();
      if (cpu) *cpu = running;
      if (node) *node = 0;
      *result = 0;
      break;
    }
    // The pointer is for the kernel to clear when the thread ends, which only a thread library of its own relies on.
    case SYS_gettid: case SYS_set_tid_address: *result = __pthread_self()->tid; break;
    case SYS_exit: {
      int status = NEXT(int);
      // The call ends the thread that makes it, and the program only with its last.
      if (!libc.threads_minus_1) _exit(status);
      pthread_exit(0);
    }
    case SYS_exit_group: _exit(NEXT(int));
    case SYS_waitid: {
      int type = NEXT(int);
      id_t id = NEXT(id_t);
      siginfo_t *info = NEXT(siginfo_t *);
      int options = NEXT(int);
      void *usage = NEXT(void *);
      // With a place for the use of resources, the host is asked as the program asked.
      *result = usage ? __syscall_ret(__orivon_raw(SYS_waitid, type, id, (uintptr_t)info, options, (uintptr_t)usage, 0))
                      : waitid(type, id, info, options);
      break;
    }
    case SYS_wait4: {
      pid_t pid = NEXT(pid_t);
      int *status = NEXT(int *);
      int options = NEXT(int);
      *result = wait4(pid, status, options, NEXT(struct rusage *));
      break;
    }
    case SYS_pidfd_getfd: {
      int process = NEXT(int), fd = NEXT(int);
      *result = __syscall_ret(__orivon_raw(SYS_pidfd_getfd, process, fd, NEXT(unsigned), 0, 0, 0));
      break;
    }
    case SYS_clone: *result = clone_raw(ap); break;
    case SYS_execve: {
      const char *path = NEXT(const char *);
      char *const *args = NEXT(char *const *);
      *result = execve(path, args, NEXT(char *const *));
      break;
    }
    case SYS_execveat: {
      int folder = NEXT(int);
      const char *path = NEXT(const char *);
      char *const *args = NEXT(char *const *), *const *env = NEXT(char *const *);
      int flags = NEXT(int);
      if (flags & AT_EMPTY_PATH && path && !*path) *result = fexecve(folder, args, env);
      else if (path && (*path == '/' || folder == AT_FDCWD)) *result = execve(path, args, env);
      else *result = fail(ENOSYS);
      break;
    }
    case SYS_getrandom: *result = random_bytes(ap); break;
    default:
      return 0;
  }
  return 1;
}
