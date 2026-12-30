// readdir_r: the next entry copied into the caller's own struct. A caller sizes it as readdir_r(3) says, offsetof(struct dirent,
// d_name) and NAME_MAX + 1, so nothing past the name is written: d_off and d_reclen, which this library's struct keeps behind the
// name, are set only through __orivon_readdir_r_whole, which <dirent.h> picks where the compiler knows the buffer is a whole struct.
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <stddef.h>
#include <string.h>

static int next_entry(DIR *restrict dir, struct dirent *restrict entry, struct dirent **restrict result, int whole) {
  int before = errno;
  errno = 0;
  struct dirent *next = (readdir)(dir);
  int error = errno;
  errno = before;
  *result = 0;
  if (!next) return error;
  size_t length = strnlen(next->d_name, NAME_MAX + 1);
  if (length > NAME_MAX) return ENAMETOOLONG;
  memcpy(entry, next, offsetof(struct dirent, d_name) + length + 1);
  if (whole) {
    entry->d_off = next->d_off;
    entry->d_reclen = next->d_reclen;
  }
  *result = entry;
  return 0;
}

int(readdir_r)(DIR *restrict dir, struct dirent *restrict entry, struct dirent **restrict result) {
  return next_entry(dir, entry, result, 0);
}

int __orivon_readdir_r_whole(DIR *restrict dir, struct dirent *restrict entry, struct dirent **restrict result) {
  return next_entry(dir, entry, result, 1);
}
