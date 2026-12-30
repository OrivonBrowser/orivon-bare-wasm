// Shared by this folder's tests: a call's answer and, when it failed, errno by name.
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>

// A line at a time, so that what was printed before a hang is seen.
__attribute__((constructor)) static void lines(void) { setvbuf(stdout, 0, _IOLBF, 0); }

static const char *en(int e) {
  static char other[24];
  switch (e) {
#define E(n) case n: return #n;
    E(EPERM) E(ENOENT) E(EINTR) E(EIO) E(ENXIO) E(E2BIG) E(EBADF) E(ECHILD) E(EAGAIN) E(ENOMEM) E(EACCES) E(EFAULT) E(EBUSY) E(EEXIST)
    E(EXDEV) E(ENODEV) E(ENOTDIR) E(EISDIR) E(EINVAL) E(ENFILE) E(EMFILE) E(ENOTTY) E(EFBIG) E(ENOSPC) E(ESPIPE) E(EROFS) E(EMLINK)
    E(EPIPE) E(ERANGE) E(ENAMETOOLONG) E(ENOLCK) E(ENOSYS) E(ENOTEMPTY) E(ELOOP) E(EOVERFLOW) E(EOPNOTSUPP) E(EDEADLK) E(EILSEQ)
    E(ENODATA) E(ENOTSOCK) E(EDQUOT) E(ESTALE)
#undef E
  }
  snprintf(other, sizeof other, "errno %d", e);
  return other;
}

static void ck_(const char *what, long long r) {
  int e = errno;
  if (r == -1) printf("%s = -1 %s\n", what, en(e));
  else printf("%s = %lld\n", what, r);
  errno = 0;
}
#define CK(what, call) (errno = 0, ck_(what, (long long)(call)))
// A call that answers a descriptor: its number is not part of the fact.
#define CKFD(what, fd, call) (errno = 0, (fd) = (call), ck_(what, (fd) < 0 ? -1 : 0))
// A call that answers a pointer.
#define CKP(what, p, call) (errno = 0, (p) = (call), ck_(what, (p) == NULL ? -1 : 0))

static void put(const char *path, const char *text) {
  int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
  if (fd < 0 || write(fd, text, strlen(text)) != (ssize_t)strlen(text)) printf("put %s failed %s\n", path, en(errno));
  if (fd >= 0) close(fd);
}
static const char *slurp(const char *path) {
  // Two answers may be printed by one printf.
  static char buffers[4][4096];
  static unsigned next;
  char *b = buffers[next++ % 4];
  int fd = open(path, O_RDONLY);
  if (fd < 0) { snprintf(b, 4096, "<%s>", en(errno)); return b; }
  ssize_t n = read(fd, b, 4095);
  if (n < 0) snprintf(b, 4096, "<%s>", en(errno)); else b[n] = 0;
  close(fd);
  return b;
}
static long long size_of(const char *path) { struct stat s; return stat(path, &s) ? -1 : (long long)s.st_size; }
