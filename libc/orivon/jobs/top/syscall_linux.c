// syscall(2) as a program writes it, with Linux's O_, SOCK_ and SHUT_ numbers: the calls that take one go where the program's
// own function call goes, which translates, and every other number is read as syscall() reads it.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <mqueue.h>
#include <signal.h>
#include <stdint.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/inotify.h>
#include <sys/signalfd.h>
#include <sys/socket.h>
#include <sys/syscall.h>
#include <sys/timerfd.h>
#include <unistd.h>
#include <orivon_address.h>
#include "syscall_table.h"
#include "../../files/bottom/linux_numbers.h"
#undef syscall

int __orivon_openat(int, const char *, int, ...);
int __orivon_fcntl(int, int, ...);
int __orivon_pipe2(int[2], int);
int __orivon_dup3(int, int, int);
int __orivon_eventfd(unsigned, int);
int __orivon_epoll_create1(int);
int __orivon_inotify_init1(int);
int __orivon_signalfd(int, const sigset_t *, int);
int __orivon_timerfd_create(int, int);
int __orivon_socket(int, int, int);
int __orivon_socketpair(int, int, int, int[2]);
int __orivon_accept4(int, struct sockaddr *restrict, socklen_t *restrict, int);
int __orivon_shutdown(int, int);
int __orivon_mq_getattr(mqd_t, struct mq_attr *);
int __orivon_mq_setattr(mqd_t, const struct mq_attr *restrict, struct mq_attr *restrict);

static long __orivon_syscall_again(long number, ...) {
  va_list list;
  va_start(list, number);
  long result = __orivon_syscall_list(number, &list);
  va_end(list);
  return result;
}

// struct open_how is three 64-bit words, its flags the first.
static long open_how(int folder, const char *path, const unsigned char *how, size_t size) {
  uint64_t copy[3];
  if (size != sizeof copy) return __orivon_syscall_again(SYS_openat2, folder, path, how, size);
  memcpy(copy, how, sizeof copy);
  if (!(copy[0] >> 32)) copy[0] = (unsigned)wire_flags((int)copy[0]);
  return __orivon_syscall_again(SYS_openat2, folder, path, copy, size);
}

long __orivon_syscall_fn(long number, ...) {
  va_list list;
  va_start(list, number);
  long result;
  switch (number) {
    case SYS_openat: {
      int folder = va_arg(list, int);
      const char *path = va_arg(list, const char *);
      int flags = va_arg(list, int);
      if (__orivon_bad_string(path)) { errno = EFAULT; result = -1; }
      else result = __orivon_openat(folder, path, flags, va_arg(list, mode_t));
      break;
    }
    case SYS_openat2: {
      int folder = va_arg(list, int);
      const char *path = va_arg(list, const char *);
      const unsigned char *how = va_arg(list, const unsigned char *);
      size_t size = va_arg(list, size_t);
      if (size == 24 && (__orivon_bad(how, size) || __orivon_bad_string(path))) { errno = EFAULT; result = -1; }
      else result = open_how(folder, path, how, size);
      break;
    }
    case SYS_fcntl: {
      int fd = va_arg(list, int), command = va_arg(list, int);
      result = __orivon_fcntl(fd, command, va_arg(list, void *));
      break;
    }
    case SYS_pipe2: {
      int *ends = va_arg(list, int *);
      result = __orivon_pipe2(ends, va_arg(list, int));
      break;
    }
    case SYS_dup3: {
      int from = va_arg(list, int), to = va_arg(list, int);
      result = __orivon_dup3(from, to, va_arg(list, int));
      break;
    }
    case SYS_eventfd2: {
      unsigned count = va_arg(list, unsigned);
      result = __orivon_eventfd(count, va_arg(list, int));
      break;
    }
    case SYS_epoll_create1: result = __orivon_epoll_create1(va_arg(list, int)); break;
    case SYS_inotify_init1: result = __orivon_inotify_init1(va_arg(list, int)); break;
    case SYS_signalfd4: {
      int fd = va_arg(list, int);
      const sigset_t *set = va_arg(list, const sigset_t *);
      (void)va_arg(list, size_t);
      result = __orivon_signalfd(fd, set, va_arg(list, int));
      break;
    }
    case SYS_timerfd_create: {
      int clock = va_arg(list, int);
      result = __orivon_timerfd_create(clock, va_arg(list, int));
      break;
    }
    case SYS_socket: {
      int domain = va_arg(list, int), type = va_arg(list, int);
      result = __orivon_socket(domain, type, va_arg(list, int));
      break;
    }
    case SYS_socketpair: {
      int domain = va_arg(list, int), type = va_arg(list, int), protocol = va_arg(list, int);
      result = __orivon_socketpair(domain, type, protocol, va_arg(list, int *));
      break;
    }
    case SYS_accept4: {
      int fd = va_arg(list, int);
      struct sockaddr *address = va_arg(list, struct sockaddr *);
      socklen_t *length = va_arg(list, socklen_t *);
      result = __orivon_accept4(fd, address, length, va_arg(list, int));
      break;
    }
    case SYS_shutdown: {
      int fd = va_arg(list, int);
      result = __orivon_shutdown(fd, va_arg(list, int));
      break;
    }
    case SYS_mq_open: {
      const char *name = va_arg(list, const char *);
      int flags = va_arg(list, int);
      mode_t mode = va_arg(list, mode_t);
      result = __orivon_syscall_again(number, name, wire_flags(flags), mode, va_arg(list, void *));
      break;
    }
    case SYS_mq_getsetattr: {
      mqd_t queue = va_arg(list, mqd_t);
      const struct mq_attr *wanted = va_arg(list, const struct mq_attr *);
      struct mq_attr *old = va_arg(list, struct mq_attr *);
      // As Linux, which takes O_NONBLOCK and no other flag here.
      if (wanted && wanted->mq_flags & ~(long)L_NONBLOCK) { errno = EINVAL; result = -1; }
      // With neither structure it still says whether the queue is one.
      else { struct mq_attr unused; result = wanted ? __orivon_mq_setattr(queue, wanted, old) : __orivon_mq_getattr(queue, old ? old : &unused); }
      break;
    }
    default: result = __orivon_syscall_list(number, &list);
  }
  va_end(list);
  return result;
}
