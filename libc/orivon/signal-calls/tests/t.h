/* What the tests of this folder share: facts printed one a line. */
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static inline const char *en(int e) {
  switch (e) {
    case 0: return "0"; case EINTR: return "EINTR"; case EINVAL: return "EINVAL"; case EAGAIN: return "EAGAIN";
    case EPERM: return "EPERM"; case ESPIPE: return "ESPIPE"; case ESRCH: return "ESRCH"; case EBADF: return "EBADF"; case ENOMEM: return "ENOMEM";
    case ENOTSUP: return "ENOTSUP"; case ENOSYS: return "ENOSYS"; case EFAULT: return "EFAULT"; case ETIMEDOUT: return "ETIMEDOUT";
    case ECANCELED: return "ECANCELED"; case EPIPE: return "EPIPE"; case ECHILD: return "ECHILD"; case ENOENT: return "ENOENT";
    default: { static char b[16]; snprintf(b, sizeof b, "errno%d", e); return b; }
  }
}
/* A call's return value and, when it failed, the errno. */
#define R(what, call) do { errno = 0; long r_ = (long)(call); int e_ = errno; printf("%s: %ld %s\n", what, r_, r_ < 0 ? en(e_) : "-"); fflush(stdout); } while (0)
#define SAY(...) do { printf(__VA_ARGS__); putchar('\n'); fflush(stdout); } while (0)
