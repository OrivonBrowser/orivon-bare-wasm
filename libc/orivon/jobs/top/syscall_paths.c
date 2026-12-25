// syscall(2)'s calls that name a path: the library knows the working directory, so its own functions answer them.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statfs.h>
#include <sys/syscall.h>
#include <sys/xattr.h>
#include <unistd.h>
#include "syscall_table.h"

static long fail(int error) {
  errno = error;
  return -1;
}

// struct open_how is three 64-bit words. A resolve flag asks for a bound on the walk that nothing here enforces:
// ENOSYS sends a program to do the walk itself.
static long openat2(va_list *ap) {
  int folder = NEXT(int);
  const char *path = NEXT(const char *);
  const unsigned char *how = NEXT(const unsigned char *);
  size_t size = NEXT(size_t);
  uint64_t word[3];
  if (size < sizeof word) return fail(EINVAL);
  for (size_t i = sizeof word; i < size; i++)
    if (how[i]) return fail(E2BIG);
  memcpy(word, how, sizeof word);
  if (word[0] >> 32 || word[1] & ~07777ull || (word[1] && !(word[0] & (O_CREAT | (O_TMPFILE & ~O_DIRECTORY))))) return fail(EINVAL);
  if (word[2]) return fail(ENOSYS);
  return openat(folder, path, (int)word[0], (mode_t)word[1]);
}

static long attributes(long number, va_list *ap) {
  const char *path = NEXT(const char *);
  switch (number) {
    case SYS_setxattr:
    case SYS_lsetxattr: {
      const char *name = NEXT(const char *);
      const void *value = NEXT(const void *);
      size_t size = NEXT(size_t);
      int flags = NEXT(int);
      return number == SYS_setxattr ? setxattr(path, name, value, size, flags) : lsetxattr(path, name, value, size, flags);
    }
    case SYS_getxattr:
    case SYS_lgetxattr: {
      const char *name = NEXT(const char *);
      void *value = NEXT(void *);
      size_t size = NEXT(size_t);
      return number == SYS_getxattr ? getxattr(path, name, value, size) : lgetxattr(path, name, value, size);
    }
    case SYS_listxattr:
    case SYS_llistxattr: {
      char *list = NEXT(char *);
      size_t size = NEXT(size_t);
      return number == SYS_listxattr ? listxattr(path, list, size) : llistxattr(path, list, size);
    }
    default: {
      const char *name = NEXT(const char *);
      return number == SYS_removexattr ? removexattr(path, name) : lremovexattr(path, name);
    }
  }
}

// The calls whose first two arguments are a folder and a path in it.
static long at(long number, va_list *ap) {
  int folder = NEXT(int);
  const char *path = NEXT(const char *);
  switch (number) {
    case SYS_openat: {
      int flags = NEXT(int);
      return openat(folder, path, flags, NEXT(mode_t));
    }
    case SYS_mknodat: {
      mode_t mode = NEXT(mode_t);
      return mknodat(folder, path, mode, NEXT(unsigned));
    }
    case SYS_mkdirat:
      return mkdirat(folder, path, NEXT(mode_t));
    case SYS_unlinkat:
      return unlinkat(folder, path, NEXT(int));
    case SYS_faccessat:
      return faccessat(folder, path, NEXT(int), 0);
    case SYS_faccessat2: {
      int mode = NEXT(int);
      return faccessat(folder, path, mode, NEXT(int));
    }
    case SYS_fchmodat:
      return fchmodat(folder, path, NEXT(mode_t), 0);
    case SYS_fchmodat2: {
      mode_t mode = NEXT(mode_t);
      return fchmodat(folder, path, mode, NEXT(int));
    }
    case SYS_fchownat: {
      uid_t user = NEXT(uid_t);
      gid_t group = NEXT(gid_t);
      return fchownat(folder, path, user, group, NEXT(int));
    }
    case SYS_readlinkat: {
      char *buffer = NEXT(char *);
      return readlinkat(folder, path, buffer, NEXT(size_t));
    }
    case SYS_newfstatat: {
      struct stat *status = NEXT(struct stat *);
      return fstatat(folder, path, status, NEXT(int));
    }
    case SYS_utimensat: {
      const struct timespec *times = NEXT(const struct timespec *);
      int flags = NEXT(int);
      // Linux takes a null path for the descriptor itself.
      return path ? utimensat(folder, path, times, flags) : futimens(folder, times);
    }
  }
  return -1;
}

hidden int __orivon_sys_paths(long number, va_list *ap, long *result) {
  switch (number) {
    case SYS_openat: case SYS_mknodat: case SYS_mkdirat: case SYS_unlinkat: case SYS_faccessat: case SYS_faccessat2:
    case SYS_fchmodat: case SYS_fchmodat2: case SYS_fchownat: case SYS_readlinkat: case SYS_newfstatat:
    case SYS_utimensat:
      *result = at(number, ap);
      break;
    case SYS_setxattr: case SYS_lsetxattr: case SYS_getxattr: case SYS_lgetxattr: case SYS_listxattr:
    case SYS_llistxattr: case SYS_removexattr: case SYS_lremovexattr:
      *result = attributes(number, ap);
      break;
    case SYS_openat2:
      *result = openat2(ap);
      break;
    case SYS_getcwd: {
      char *buffer = NEXT(char *);
      size_t size = NEXT(size_t);
      // The call answers the length with its end, and never allocates as the function does for a null pointer. As
      // Linux, a room too small is told before a pointer that cannot be written.
      char found[PATH_MAX];
      if (!getcwd(found, sizeof found)) *result = -1;
      else if (strlen(found) + 1 > size) *result = fail(ERANGE);
      else if (!buffer) *result = fail(EFAULT);
      else *result = getcwd(buffer, size) ? (long)strlen(buffer) + 1 : -1;
      break;
    }
    case SYS_symlinkat: {
      const char *target = NEXT(const char *);
      int folder = NEXT(int);
      *result = symlinkat(target, folder, NEXT(const char *));
      break;
    }
    case SYS_linkat:
    case SYS_renameat:
    case SYS_renameat2: {
      int from = NEXT(int);
      const char *old = NEXT(const char *);
      int to = NEXT(int);
      const char *next = NEXT(const char *);
      if (number == SYS_linkat) *result = linkat(from, old, to, next, NEXT(int));
      else *result = renameat2(from, old, to, next, number == SYS_renameat ? 0 : NEXT(unsigned));
      break;
    }
    case SYS_statfs: {
      const char *path = NEXT(const char *);
      *result = statfs(path, NEXT(struct statfs *));
      break;
    }
    case SYS_truncate: {
      const char *path = NEXT(const char *);
      *result = truncate(path, NEXT(off_t));
      break;
    }
    case SYS_chdir:
      *result = chdir(NEXT(const char *));
      break;
    default:
      return 0;
  }
  return 1;
}
