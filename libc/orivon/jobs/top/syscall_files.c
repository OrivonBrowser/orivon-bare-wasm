// syscall(2)'s calls on descriptors: the library keeps what a descriptor is, so its own functions answer them.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <sys/sendfile.h>
#include <sys/stat.h>
#include <sys/statfs.h>
#include <sys/syscall.h>
#include <sys/uio.h>
#include <sys/xattr.h>
#include <dirent.h>
#include <unistd.h>
#include "syscall_table.h"

int __orivon_getdents64(int fd, void *buffer, size_t length);
int __orivon_ppoll(struct pollfd *, nfds_t, const struct timespec *, const sigset_t *);

// Linux's sigset_t in these calls is 64 bits; the library's is wider.
static const sigset_t *signals_of(const void *raw, sigset_t *set) {
  if (!raw) return 0;
  sigemptyset(set);
  memcpy(set, raw, 8);
  return set;
}

// preadv and its like take an offset as two words, whatever the size of long.
static off_t halves(va_list *ap) {
  unsigned low = NEXT(unsigned), high = NEXT(unsigned);
  return (off_t)((unsigned long long)high << 32 | low);
}

static long vectors(long number, va_list *ap) {
  int fd = NEXT(int);
  const struct iovec *iov = NEXT(const struct iovec *);
  int count = NEXT(int);
  off_t at = halves(ap);
  if (number == SYS_preadv) return preadv(fd, iov, count, at);
  if (number == SYS_pwritev) return pwritev(fd, iov, count, at);
  int flags = NEXT(int);
  return number == SYS_preadv2 ? preadv2(fd, iov, count, at, flags) : pwritev2(fd, iov, count, at, flags);
}

static long waits(long number, va_list *ap) {
  sigset_t set;
  if (number == SYS_epoll_pwait) {
    int fd = NEXT(int);
    struct epoll_event *events = NEXT(struct epoll_event *);
    int most = NEXT(int), timeout = NEXT(int);
    return epoll_pwait(fd, events, most, timeout, signals_of(NEXT(const void *), &set));
  }
  if (number == SYS_ppoll) {
    struct pollfd *fds = NEXT(struct pollfd *);
    nfds_t count = NEXT(nfds_t);
    const struct timespec *timeout = NEXT(const struct timespec *);
    return __orivon_ppoll(fds, count, timeout, signals_of(NEXT(const void *), &set));
  }
  if (number == SYS_epoll_pwait2) {
    int fd = NEXT(int);
    struct epoll_event *events = NEXT(struct epoll_event *);
    int most = NEXT(int);
    const struct timespec *timeout = NEXT(const struct timespec *);
    return epoll_pwait2(fd, events, most, timeout, signals_of(NEXT(const void *), &set));
  }
  int count = NEXT(int);
  fd_set *read = NEXT(fd_set *), *write = NEXT(fd_set *), *except = NEXT(fd_set *);
  const struct timespec *timeout = NEXT(const struct timespec *);
  const void *const *mask = NEXT(const void *const *);
  return pselect(count, read, write, except, timeout, signals_of(mask ? *mask : 0, &set));
}

static long transfer(long number, va_list *ap) {
  int fd = NEXT(int);
  switch (number) {
    case SYS_read: {
      void *data = NEXT(void *);
      return read(fd, data, NEXT(size_t));
    }
    case SYS_write: {
      const void *data = NEXT(const void *);
      return write(fd, data, NEXT(size_t));
    }
    case SYS_readv:
    case SYS_writev: {
      const struct iovec *iov = NEXT(const struct iovec *);
      int count = NEXT(int);
      return number == SYS_readv ? readv(fd, iov, count) : writev(fd, iov, count);
    }
    case SYS_pread64: {
      void *data = NEXT(void *);
      size_t length = NEXT(size_t);
      return pread(fd, data, length, NEXT(off_t));
    }
    case SYS_pwrite64: {
      const void *data = NEXT(const void *);
      size_t length = NEXT(size_t);
      return pwrite(fd, data, length, NEXT(off_t));
    }
    case SYS_sendfile: {
      int in = NEXT(int);
      off_t *offset = NEXT(off_t *);
      return sendfile(fd, in, offset, NEXT(size_t));
    }
    case SYS_lseek: {
      off_t offset = NEXT(off_t);
      off_t at = lseek(fd, offset, NEXT(int));
      if (at != (long)at) {
        errno = EOVERFLOW;
        return -1;
      }
      return at;
    }
  }
  return -1;
}

hidden int __orivon_sys_files(long number, va_list *ap, long *result) {
  switch (number) {
    case SYS_read: case SYS_write: case SYS_readv: case SYS_writev: case SYS_pread64: case SYS_pwrite64:
    case SYS_sendfile: case SYS_lseek:
      *result = transfer(number, ap);
      break;
    case SYS_preadv: case SYS_pwritev: case SYS_preadv2: case SYS_pwritev2:
      *result = vectors(number, ap);
      break;
    case SYS_epoll_pwait: case SYS_epoll_pwait2: case SYS_ppoll: case SYS_pselect6:
      *result = waits(number, ap);
      break;
    case SYS_eventfd2: {
      unsigned initial = NEXT(unsigned);
      int flags = NEXT(int);
      *result = flags & ~(EFD_SEMAPHORE | EFD_CLOEXEC | EFD_NONBLOCK) ? (errno = EINVAL, -1) : eventfd(initial, flags);
      break;
    }
    case SYS_epoll_create1:
      *result = epoll_create1(NEXT(int));
      break;
    case SYS_epoll_ctl: {
      int fd = NEXT(int), op = NEXT(int), target = NEXT(int);
      struct epoll_event *event = NEXT(struct epoll_event *);
      // The event is read before the descriptors are looked at.
      *result = op != EPOLL_CTL_DEL && !event ? (errno = EFAULT, -1) : epoll_ctl(fd, op, target, event);
      break;
    }
    case SYS_dup:
      *result = dup(NEXT(int));
      break;
    case SYS_pipe2: {
      int *ends = NEXT(int *);
      int flags = NEXT(int);
      *result = flags & ~(O_CLOEXEC | O_NONBLOCK | O_DIRECT) ? (errno = EINVAL, -1) : pipe2(ends, flags);
      break;
    }
    case SYS_dup3: {
      int from = NEXT(int), to = NEXT(int);
      *result = dup3(from, to, NEXT(int));
      break;
    }
    case SYS_fcntl: {
      int fd = NEXT(int), command = NEXT(int);
      *result = fcntl(fd, command, NEXT(void *));
      break;
    }
    case SYS_ioctl: {
      int fd = NEXT(int), request = NEXT(int);
      *result = ioctl(fd, request, NEXT(void *));
      break;
    }
    case SYS_flock: {
      int fd = NEXT(int);
      *result = flock(fd, NEXT(int));
      break;
    }
    case SYS_fstatfs: {
      int fd = NEXT(int);
      *result = fstatfs(fd, NEXT(struct statfs *));
      break;
    }
    case SYS_ftruncate: {
      int fd = NEXT(int);
      *result = ftruncate(fd, NEXT(off_t));
      break;
    }
    case SYS_fallocate: {
      int fd = NEXT(int), mode = NEXT(int);
      off_t offset = NEXT(off_t);
      *result = fallocate(fd, mode, offset, NEXT(off_t));
      break;
    }
    case SYS_fadvise64: {
      int fd = NEXT(int);
      off_t offset = NEXT(off_t), length = NEXT(off_t);
      int error = posix_fadvise(fd, offset, length, NEXT(int));
      if (error) errno = error;
      *result = error ? -1 : 0;
      break;
    }
    case SYS_close:
      *result = close(NEXT(int));
      break;
    case SYS_getdents64: {
      int fd = NEXT(int);
      void *entries = NEXT(void *);
      *result = __orivon_getdents64(fd, entries, NEXT(unsigned));
      break;
    }
    case SYS_fstat: {
      int fd = NEXT(int);
      *result = fstat(fd, NEXT(struct stat *));
      break;
    }
    case SYS_fsync:
      *result = fsync(NEXT(int));
      break;
    case SYS_fdatasync:
      *result = fdatasync(NEXT(int));
      break;
    case SYS_fchdir:
      *result = fchdir(NEXT(int));
      break;
    case SYS_fchmod: {
      int fd = NEXT(int);
      *result = fchmod(fd, NEXT(mode_t));
      break;
    }
    case SYS_fchown: {
      int fd = NEXT(int);
      uid_t user = NEXT(uid_t);
      *result = fchown(fd, user, NEXT(gid_t));
      break;
    }
    case SYS_fsetxattr: {
      int fd = NEXT(int);
      const char *name = NEXT(const char *);
      const void *value = NEXT(const void *);
      size_t size = NEXT(size_t);
      *result = fsetxattr(fd, name, value, size, NEXT(int));
      break;
    }
    case SYS_fgetxattr: {
      int fd = NEXT(int);
      const char *name = NEXT(const char *);
      void *value = NEXT(void *);
      *result = fgetxattr(fd, name, value, NEXT(size_t));
      break;
    }
    case SYS_flistxattr: {
      int fd = NEXT(int);
      char *list = NEXT(char *);
      *result = flistxattr(fd, list, NEXT(size_t));
      break;
    }
    case SYS_fremovexattr: {
      int fd = NEXT(int);
      *result = fremovexattr(fd, NEXT(const char *));
      break;
    }
    default:
      return 0;
  }
  return 1;
}
