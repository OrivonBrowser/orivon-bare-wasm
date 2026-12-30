// linux: no, it asks the host by WASI's own calls
// covers: w:path_open w:fd_fdstat_get
// A folder opened with the rights another folder has, as Rust's WASI crates do, and the C library's open for writing beside it.
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <wasi/api.h>

static int folder(void) {
  __wasi_prestat_t what;
  for (int fd = 3; fd < 8; fd++) if (__wasi_fd_prestat_get(fd, &what) == 0) return fd;
  return 0x7fff0000;
}

int main(void) {
  int top = folder(), again, inner;
  __wasi_fdstat_t rights;
  mkdir("d", 0755);
  printf("the rights of a folder: %d\n", __wasi_fd_fdstat_get(top, &rights));
  char here[4096]; getcwd(here, sizeof here); strcat(here, "/d");
  printf("opened with them: %d\n", __wasi_path_open(top, 0, here + 1, __WASI_OFLAGS_DIRECTORY, rights.fs_rights_base, rights.fs_rights_inheriting, 0, &again));
  printf("a file made in it: %d\n", __wasi_path_open(again, 0, "f", __WASI_OFLAGS_CREAT, __WASI_RIGHTS_FD_WRITE, 0, 0, &inner));
  printf("written: %zd\n", write(inner, "abc", 3));
  __wasi_ciovec_t bytes = {(const uint8_t *)"x", 1}; __wasi_size_t n;
  printf("the folder written: %s\n", strerror(__wasi_fd_write(again, &bytes, 1, &n)));
  struct stat s; stat("d/f", &s);
  printf("size %d\n", (int)s.st_size);
  const int modes[] = {O_WRONLY, O_RDWR};
  for (int i = 0; i < 2; i++) for (int dir = 0; dir < 2; dir++) printf("open for writing: %d %s\n", open("d", modes[i] | (dir ? O_DIRECTORY : 0)), strerror(errno));
  printf("open to read: %d\n", open("d", O_RDONLY | O_DIRECTORY) >= 0);
  return 0;
}
