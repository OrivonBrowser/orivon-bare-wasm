// readdir_r: the next entry copied into the caller's own struct. The name is bounded by NAME_MAX, as glibc's caller sizes it.
#include <dirent.h>
#define _GNU_SOURCE
#include <errno.h>
#include <limits.h>
#include <stddef.h>
#include <string.h>

int readdir_r(DIR *restrict dir, struct dirent *restrict entry, struct dirent **restrict result) {
  int before = errno;
  errno = 0;
  struct dirent *next = readdir(dir);
  int error = errno;
  errno = before;
  *result = 0;
  if (!next) return error;
  size_t length = strnlen(next->d_name, NAME_MAX + 1);
  if (length > NAME_MAX) return ENAMETOOLONG;
  memcpy(entry, next, offsetof(struct dirent, d_name) + length + 1);
  // This library's struct has these behind the name, where the copy above ends.
  entry->d_off = next->d_off;
  entry->d_reclen = next->d_reclen;
  *result = entry;
  return 0;
}
