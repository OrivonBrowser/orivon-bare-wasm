// getdents and posix_getdents: entries of an open folder, packed into the caller's buffer, from the folder's position.
// syscall(SYS_getdents64) has a layout of its own, Linux's, which a program declares for itself.
#include <dirent.h>
#define _GNU_SOURCE
#include <errno.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <unistd.h>
#include <wasi/api.h>
#include <wasi/libc.h>

int __orivon_filetype_dt(int type);

struct linux_dirent64 {
  uint64_t d_ino;
  int64_t d_off;
  unsigned short d_reclen;
  unsigned char d_type;
  char d_name[];
};

static int entries(int fd, void *buffer, size_t length, int linux_layout) {
  unsigned char raw[2048];
  __wasi_filesize_t cookie;
  __wasi_errno_t error = __wasi_fd_tell(fd, &cookie);
  if (error) { errno = error == ENOTCAPABLE ? ENOTDIR : error; return -1; }
  size_t used = 0;
  for (;;) {
    __wasi_size_t got = 0;
    error = __wasi_fd_readdir(fd, raw, sizeof raw, cookie, &got);
    if (error) { errno = error; return -1; }
    size_t at = 0;
    while (at + sizeof(__wasi_dirent_t) <= got) {
      __wasi_dirent_t entry;
      memcpy(&entry, raw + at, sizeof entry);
      if (at + sizeof entry + entry.d_namlen > got) break;
      if (!linux_layout && entry.d_namlen >= sizeof((struct dirent *)0)->d_name) { errno = EOVERFLOW; return -1; }
      size_t size = linux_layout ? (offsetof(struct linux_dirent64, d_name) + entry.d_namlen + 1 + 7) & ~(size_t)7 : sizeof(struct dirent);
      if (used + size > length) {
        if (used == 0) { errno = EINVAL; return -1; }
        goto done;
      }
      // What the host gives no type is a named pipe, as stat() reads it.
      int named = __orivon_filetype_dt(entry.d_type);
      unsigned char type = named == DT_UNKNOWN ? DT_FIFO : named;
      char *name;
      if (linux_layout) {
        struct linux_dirent64 *out = (void *)((char *)buffer + used);
        out->d_ino = entry.d_ino;
        out->d_off = entry.d_next;
        out->d_reclen = size;
        out->d_type = type;
        name = out->d_name;
      } else {
        struct dirent *out = (void *)((char *)buffer + used);
        out->d_ino = entry.d_ino;
        out->d_off = entry.d_next;
        out->d_reclen = size;
        out->d_type = type;
        name = out->d_name;
      }
      memcpy(name, raw + at + sizeof entry, entry.d_namlen);
      name[entry.d_namlen] = 0;
      used += size;
      cookie = entry.d_next;
      at += sizeof entry + entry.d_namlen;
    }
    if (got < sizeof raw) break;
  }
done:;
  __wasi_filesize_t moved;
  error = __wasi_fd_seek(fd, cookie, __WASI_WHENCE_SET, &moved);
  if (error) { errno = error; return -1; }
  return used;
}

int getdents(int fd, struct dirent *buffer, size_t length) { return entries(fd, buffer, length, 0); }

int __orivon_getdents64(int fd, void *buffer, size_t length) { return entries(fd, buffer, length, 1); }

ssize_t posix_getdents(int fd, void *buffer, size_t length, int flags) {
  if (flags) { errno = EOPNOTSUPP; return -1; }
  return getdents(fd, buffer, length);
}
