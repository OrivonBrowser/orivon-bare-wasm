// What a call answered, as facts: "ok", a value, or the name of errno.
#include <errno.h>
#include <stdio.h>
#include <string.h>
static const char *en(int e) {
  switch (e) {
#define N(x) case x: return #x;
  N(EPERM) N(ENOENT) N(ESRCH) N(EINTR) N(EIO) N(ENXIO) N(E2BIG) N(ENOEXEC) N(EBADF) N(ECHILD) N(EAGAIN) N(ENOMEM) N(EACCES) N(EFAULT) N(EBUSY)
  N(EEXIST) N(EXDEV) N(ENODEV) N(ENOTDIR) N(EISDIR) N(EINVAL) N(ENFILE) N(EMFILE) N(ENOTTY) N(ETXTBSY) N(EFBIG) N(ENOSPC) N(ESPIPE) N(EROFS)
  N(EMLINK) N(EPIPE) N(ERANGE) N(EDEADLK) N(ENAMETOOLONG) N(ENOLCK) N(ENOSYS) N(ENOTEMPTY) N(ELOOP) N(ENODATA) N(EOVERFLOW) N(ENOTSUP)
  N(EINPROGRESS) N(ECANCELED) N(ETIMEDOUT)
#undef N
  }
  static char b[16]; snprintf(b, sizeof b, "errno%d", e); return b;
}
// R("label", call): prints "label: <value>" or "label: -1 ENAME".
#define R(label, call) do { errno = 0; long long r_ = (long long)(call); int e_ = errno; if (r_ == -1) printf("%s: -1 %s\n", label, en(e_)); else printf("%s: %lld\n", label, r_); fflush(stdout); } while (0)
#define T(label, cond) do { printf("%s: %s\n", label, (cond) ? "yes" : "NO"); fflush(stdout); } while (0)
