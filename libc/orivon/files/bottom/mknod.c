// mknod and mknodat, as musl's own, saying which numbers the file type in `mode` has (orivon_syscall.h).
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <orivon_syscall.h>

int mknodat(int fd, const char *path, mode_t mode, dev_t dev) {
  return __orivon_call(33, fd, ORIVON_ADDRESS(path), mode, dev, __ORIVON_LINUX_TYPES, 0);
}

int mknod(const char *path, mode_t mode, dev_t dev) {
  return mknodat(AT_FDCWD, path, mode, dev);
}
