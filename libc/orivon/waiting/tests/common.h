// What every test of this area prints with: a fact a line, errno by name.
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>

static const char *en(int e) {
  switch (e) {
  case 0: return "0";
#define E(x) case x: return #x;
  E(E2BIG) E(EPERM) E(ENOENT) E(ESRCH) E(EINTR) E(EIO) E(ENXIO) E(EBADF) E(ECHILD) E(EAGAIN) E(ENOMEM) E(EACCES) E(EFAULT)
  E(EBUSY) E(EEXIST) E(ENODEV) E(ENOTDIR) E(EISDIR) E(EINVAL) E(ENFILE) E(EMFILE) E(ENOTTY) E(ENOSPC) E(ESPIPE)
  E(EPIPE) E(ERANGE) E(ELOOP) E(ENOSYS) E(ENOTSOCK) E(EOPNOTSUPP) E(ENOPKG) E(ENOTCONN) E(ECONNRESET) E(ECONNREFUSED)
  E(EINPROGRESS) E(ENOPROTOOPT) E(EOVERFLOW) E(ENAMETOOLONG) E(EADDRINUSE) E(EAFNOSUPPORT) E(ENODATA)
#undef E
  }
  static char b[16]; snprintf(b, sizeof b, "E%d", e); return b;
}
// The result of a call that answers -1 on failure.
#define R(name, call) do { errno = 0; long r_ = (long)(call); if (r_ == -1) printf("%s: -1 %s\n", name, en(errno)); else printf("%s: %ld\n", name, r_); } while (0)
// The same where the number itself changes from run to run (a descriptor, a pid).
#define OK(name, call) do { errno = 0; long r_ = (long)(call); if (r_ == -1) printf("%s: -1 %s\n", name, en(errno)); else printf("%s: ok\n", name); } while (0)
// Each line is written as it is made, so that a test that hangs still shows how far it came.
__attribute__((constructor)) static void line_by_line(void) { setvbuf(stdout, NULL, _IOLBF, 0); }
