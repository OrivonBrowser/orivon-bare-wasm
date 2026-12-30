// covers: f:opendir f:readdir f:fdopendir f:rewinddir f:closedir
// A folder is read when its names are asked for: what was made or removed since opendir is seen, and a folder that is gone has none.
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
static void made(const char *p) { close(open(p, O_WRONLY | O_CREAT, 0644)); }
static int has(DIR *d, const char *name) { int n = 0; for (struct dirent *e; (e = readdir(d));) n += !strcmp(e->d_name, name); return n; }
static const char *e(void) { return errno == ENOTDIR ? "ENOTDIR" : errno == EBADF ? "EBADF" : errno == ENOENT ? "ENOENT" : strerror(errno); }
int main(void) {
  mkdir("d", 0755); made("d/old"); made("d/gone");
  DIR *d = opendir("d");
  made("d/new"); unlink("d/gone");
  printf("made since: %d\n", has(d, "new"));
  rewinddir(d);
  printf("removed since: %d\n", has(d, "gone"));
  made("d/later"); rewinddir(d);
  printf("after rewinddir: %d\n", has(d, "later"));
  rewinddir(d);
  printf("its own name: %d\n", has(d, "."));
  closedir(d);
  int fd = open("d", O_RDONLY | O_DIRECTORY);
  d = fdopendir(fd);
  made("d/more");
  printf("fdopendir: %d %d, dirfd is it %d\n", d != 0, has(d, "more"), dirfd(d) == fd);
  printf("closedir %d\n", closedir(d));
  printf("the descriptor is closed: %d\n", fcntl(fd, F_GETFD) < 0);
  fd = open("d/old", O_RDONLY);
  d = fdopendir(fd); printf("fdopendir of a file: %d %s\n", d != 0, e());
  printf("  and it stays open: %d\n", fcntl(fd, F_GETFD) >= 0);
  d = fdopendir(77); printf("fdopendir of nothing: %d %s\n", d != 0, e());
  d = fdopendir(open("d", O_PATH | O_DIRECTORY)); printf("fdopendir of O_PATH: %d %s\n", d != 0, e());
  d = opendir("d/old"); printf("opendir of a file: %d %s\n", d != 0, e());
  mkdir("empty", 0755); d = opendir("empty"); rmdir("empty"); errno = 0;
  printf("a removed folder: %d\n", readdir(d) != 0);
  closedir(d);
  return 0;
}
