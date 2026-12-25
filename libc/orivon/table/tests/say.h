// One line a call: its name, then "ok" or the name of its errno.
#include <errno.h>
#include <stdio.h>

static inline const char *why(int number) {
  switch (number) {
    case 0: return "ok"; case EPERM: return "EPERM"; case ENOENT: return "ENOENT"; case ESRCH: return "ESRCH"; case EINTR: return "EINTR";
    case EIO: return "EIO"; case EBADF: return "EBADF"; case EAGAIN: return "EAGAIN"; case EACCES: return "EACCES"; case EFAULT: return "EFAULT";
    case EINVAL: return "EINVAL"; case ENOTTY: return "ENOTTY"; case ENOSYS: return "ENOSYS"; case ENOTSOCK: return "ENOTSOCK";
    case EOPNOTSUPP: return "EOPNOTSUPP"; case EAFNOSUPPORT: return "EAFNOSUPPORT"; case EPROTONOSUPPORT: return "EPROTONOSUPPORT";
    case ESOCKTNOSUPPORT: return "ESOCKTNOSUPPORT"; case ENOPROTOOPT: return "ENOPROTOOPT"; case ENODEV: return "ENODEV";
  }
  return "other";
}
#define SAY(text, call) do { errno = 0; long r_ = (long)(call); printf("%s: %s\n", text, r_ == -1 ? why(errno) : "ok"); fflush(stdout); } while (0)
