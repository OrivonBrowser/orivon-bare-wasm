#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

static inline const char *err(void) {
  switch (errno) {
    case 0: return "ok"; case EADDRINUSE: return "EADDRINUSE"; case ECONNREFUSED: return "ECONNREFUSED"; case ENOENT: return "ENOENT";
    case ENOTCONN: return "ENOTCONN"; case EINVAL: return "EINVAL"; case EAGAIN: return "EAGAIN"; case EPIPE: return "EPIPE";
    case EPROTOTYPE: return "EPROTOTYPE"; case EPERM: return "EPERM"; case EBADF: return "EBADF"; case EOPNOTSUPP: return "EOPNOTSUPP";
    case ENXIO: return "ENXIO"; case EISCONN: return "EISCONN"; case ECONNRESET: return "ECONNRESET"; case EDESTADDRREQ: return "EDESTADDRREQ";
    case EMSGSIZE: return "EMSGSIZE"; case EAFNOSUPPORT: return "EAFNOSUPPORT"; case EPROTONOSUPPORT: return "EPROTONOSUPPORT";
    case EADDRNOTAVAIL: return "EADDRNOTAVAIL"; case ENOTSOCK: return "ENOTSOCK"; case ENODEV: return "ENODEV"; case EINPROGRESS: return "EINPROGRESS";
#ifdef ESOCKTNOSUPPORT
    case ESOCKTNOSUPPORT: return "ESOCKTNOSUPPORT";
#endif
    default: return "other";
  }
}
#define RESULT(x) do { long r_ = (x); printf("%s: %ld %s\n", #x, r_ < 0 ? -1 : r_, r_ < 0 ? err() : ""); } while (0)

static inline socklen_t unix_name(struct sockaddr_un *a, const char *path) {
  memset(a, 0, sizeof *a);
  a->sun_family = AF_UNIX;
  size_t n = strlen(path);
  if (path[0] == '@') { memcpy(a->sun_path + 1, path + 1, n - 1); return offsetof(struct sockaddr_un, sun_path) + n; }
  strcpy(a->sun_path, path);
  return offsetof(struct sockaddr_un, sun_path) + n + 1;
}
static inline void show_name(const char *what, int (*get)(int, struct sockaddr *, socklen_t *), int fd) {
  struct sockaddr_un a;
  memset(&a, 0, sizeof a);
  socklen_t n = sizeof a;
  if (get(fd, (struct sockaddr *)&a, &n) < 0) { printf("%s: %s\n", what, err()); return; }
  if (n == sizeof(sa_family_t)) printf("%s: unnamed\n", what);
  else if (!a.sun_path[0]) printf("%s: abstract %.*s len %d\n", what, (int)(n - 3), a.sun_path + 1, (int)n);
  else printf("%s: path %s len %d\n", what, a.sun_path, (int)n);
}
