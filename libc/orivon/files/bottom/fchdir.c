// fchdir. The host moves the working folder and says its path, which the library keeps for relative paths (chdir.c).
#define _GNU_SOURCE
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <orivon_syscall.h>

int __orivon_keep_cwd(char *path);

int fchdir(int fd) {
  char *path = malloc(PATH_MAX + 1);
  if (!path) return -1;
  if (__orivon_call(50, fd, ORIVON_ADDRESS(path), PATH_MAX + 1, 0, 0, 0) < 0) {
    free(path);
    return -1;
  }
  return __orivon_keep_cwd(path);
}
