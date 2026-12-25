// preadv2 and pwritev2 over the positioned and the sequential calls. An offset of -1 means the file's own position.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <sys/uio.h>
#include <unistd.h>

#define KNOWN (RWF_HIPRI | RWF_DSYNC | RWF_SYNC | RWF_NOWAIT | RWF_APPEND)

ssize_t preadv2(int fd, const struct iovec *iov, int count, off_t offset, int flags) {
  if (flags & ~KNOWN) { errno = EOPNOTSUPP; return -1; }
  if (flags & RWF_APPEND) { errno = EOPNOTSUPP; return -1; }
  return offset == -1 ? readv(fd, iov, count) : preadv(fd, iov, count, offset);
}

ssize_t pwritev2(int fd, const struct iovec *iov, int count, off_t offset, int flags) {
  if (flags & ~KNOWN) { errno = EOPNOTSUPP; return -1; }
  ssize_t written;
  if (flags & RWF_APPEND) {
    off_t at = lseek(fd, 0, SEEK_CUR);
    off_t end = at < 0 ? -1 : lseek(fd, 0, SEEK_END);
    if (end < 0) return -1;
    written = writev(fd, iov, count);
    // With a position given, the file's own stays where it was.
    if (offset != -1) lseek(fd, at, SEEK_SET);
  } else {
    written = offset == -1 ? writev(fd, iov, count) : pwritev(fd, iov, count, offset);
  }
  if (written > 0 && (flags & (RWF_DSYNC | RWF_SYNC)) && ((flags & RWF_SYNC) ? fsync(fd) : fdatasync(fd)) != 0) return -1;
  return written;
}
