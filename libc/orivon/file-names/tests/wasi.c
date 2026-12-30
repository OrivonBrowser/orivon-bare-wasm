// What only the WASIX names show: the preopened folders, rights given up, and the device and times of a file not yet set. Written by
// hand from the table: a native program has no such calls.
// linux: no, WASIX calls
// covers: w:fd_prestat_get w:fd_prestat_dir_name w:fd_fdstat_get w:fd_filestat_get w:path_filestat_get w:fd_tell
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <wasi/api.h>
#include "say.h"
#define E(label, call) do { int r_ = (call); printf("%s: %d\n", label, r_); } while (0)
int main(void) {
  __wasi_prestat_t p; int n = 0, root = 0;
  // The library has the host keep the folders out of the way of descriptor numbers: it is asked as the library asks.
  int first = __wasi_fd_prestat_get(0x7fff0000, &p) ? 3 : 0x7fff0000;
  for (int fd = first; fd - first < 32; fd++) { if (__wasi_fd_prestat_get(fd, &p)) break; n++; uint8_t name[256] = {0}; int r = __wasi_fd_prestat_dir_name(fd, name, p.u.dir.pr_name_len); T("a folder preopen with its name", !r && p.tag == 0 && name[0]); if (!root) root = fd; }
  T("some preopen", n > 0);
  E("prestat of stdout", __wasi_fd_prestat_get(1, &p)); E("prestat closed", __wasi_fd_prestat_get(99, &p)); { uint8_t t[2]; T("dir_name short refused", __wasi_fd_prestat_dir_name(root, t, 0) != 0); if (0) E("dir_name short", __wasi_fd_prestat_dir_name(root, t, 0)); E("dir_name closed", __wasi_fd_prestat_dir_name(99, t, 2)); }
  int fd = open("f", O_CREAT | O_RDWR | O_TRUNC, 0644); write(fd, "abcdef", 6);
  __wasi_fdstat_t s; E("fdstat", __wasi_fd_fdstat_get(fd, &s)); printf("type %d append %d\n", s.fs_filetype, !!(s.fs_flags & __WASI_FDFLAGS_APPEND)); T("may read and write", (s.fs_rights_base & __WASI_RIGHTS_FD_READ) && (s.fs_rights_base & __WASI_RIGHTS_FD_WRITE)); E("fdstat closed", __wasi_fd_fdstat_get(99, &s));
  __wasi_filesize_t at; E("tell", __wasi_fd_tell(fd, &at)); printf("at %lld\n", (long long)at); E("tell closed", __wasi_fd_tell(99, &at));
  __wasi_filestat_t f; E("filestat", __wasi_fd_filestat_get(fd, &f)); printf("size %lld\n", (long long)f.size); __wasi_filedelta_t dev = f.dev; T("atime is mtime", f.atim == f.mtim); T("ctime is mtime", f.ctim == f.mtim); E("path filestat", __wasi_path_filestat_get(root, 0, "tmp", &f)); printf("tmp type %d\n", f.filetype); T("one device", f.dev == dev);
  return 0;
}
