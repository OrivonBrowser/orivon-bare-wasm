// What programs do with folders and names: fchdir back to where they were, list entries, walk a tree, make temporary names.
// build: eh
// covers: f:access f:chdir f:eaccess f:fchdir f:lseek f:posix_fadvise f:preadv2 f:pwritev2 f:readahead f:sync_file_range f:syncfs f:tmpnam
#define _GNU_SOURCE
#include <dirent.h>
#include "errname.h"
#include <fcntl.h>
#include <ftw.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/uio.h>
#include <unistd.h>
#ifdef __GLIBC__
// glibc has only the call these are made of, and its struct dirent is the call's record.
#include <sys/syscall.h>
#define getdents(fd, buffer, length) syscall(SYS_getdents64, fd, buffer, length)
#define posix_getdents(fd, buffer, length, flags) syscall(SYS_getdents64, fd, buffer, length)
#endif

static const char *err(int result) { return result < 0 ? errname(errno) : "ok"; }

static int entries;
static int visit(const char *path, const struct stat *status, int type) {
  (void)path; (void)status; (void)type;
  entries++;
  return 0;
}

int main(void) {
  if (chdir("/tmp") != 0) return 1;
  unlink("walk/sub/file"); unlink("walk/a"); rmdir("walk/sub"); rmdir("walk");
  mkdir("walk", 0755);
  mkdir("walk/sub", 0755);
  close(open("walk/sub/file", O_CREAT | O_WRONLY, 0644));
  close(open("walk/a", O_CREAT | O_WRONLY, 0644));

  int here = open(".", O_RDONLY | O_DIRECTORY);
  int sub = open("walk/sub", O_RDONLY | O_DIRECTORY);
  printf("fchdir %s\n", err(fchdir(sub)));
  char *now = get_current_dir_name();
  printf("now %s\n", strrchr(now, '/'));
  printf("relative %s\n", err(access("file", F_OK)));
  printf("back %s\n", err(fchdir(here)));
  printf("relative %s\n", err(access("walk/a", F_OK)));
  int file = open("walk/a", O_RDONLY);
  printf("fchdir a file %s\n", err(fchdir(file)));
  printf("fchdir closed %s\n", err(fchdir(999)));

  DIR *dir = opendir("walk");
  struct dirent *one, *result;
  one = malloc(offsetof(struct dirent, d_name) + 256);
  int seen = 0;
  while (readdir_r(dir, one, &result) == 0 && result) seen++;
  printf("readdir_r saw %d\n", seen);
  closedir(dir);

  int walked = open("walk", O_RDONLY | O_DIRECTORY);
  char buffer[4096];
  ssize_t got;
  int total = 0, folders = 0;
  // Room for one record at least: a record here is a whole struct dirent, and Linux packs several in as much.
  while ((got = posix_getdents(walked, buffer, sizeof(struct dirent), 0)) > 0) {
    for (ssize_t at = 0; at < got;) {
      struct dirent *entry = (struct dirent *)(buffer + at);
      total++;
      if (entry->d_type == DT_DIR) folders++;
      at += entry->d_reclen;
    }
  }
  printf("posix_getdents %d entries %d folders end %zd\n", total, folders, got);
  lseek(walked, 0, SEEK_SET);
  printf("again %s\n", getdents(walked, (void *)buffer, sizeof buffer) > 0 ? "ok" : "none");
  printf("small buffer %s\n", err((lseek(walked, 0, SEEK_SET), getdents(walked, (void *)buffer, 4))));

  int walkResult = ftw("walk", visit, 8);
  printf("ftw %d entries %d\n", walkResult, entries);

  // glibc takes TMPDIR over the folder it is given.
  unsetenv("TMPDIR");
  char *made = tempnam("/tmp", "pre");
  printf("tempnam %d %s\n", strncmp(made, "/tmp/pre", 8) == 0, err(access(made, F_OK)));
  char name[L_tmpnam];
  printf("tmpnam %d\n", tmpnam(name) != NULL && strncmp(name, "/tmp/", 5) == 0);

  printf("eaccess %s %s\n", err(eaccess("walk/a", R_OK | W_OK)), err(euidaccess("walk/none", R_OK)));

  int data = open("walk/a", O_RDWR | O_TRUNC);
  struct iovec out[2] = {{"hello ", 6}, {"world", 5}};
  printf("pwritev2 %zd\n", pwritev2(data, out, 2, -1, 0));
  printf("pwritev2 at %zd\n", pwritev2(data, out, 1, 0, RWF_DSYNC));
  printf("pwritev2 append %zd\n", pwritev2(data, out + 1, 1, 0, RWF_APPEND));
  char in[64] = {0};
  struct iovec into = {in, sizeof in};
  printf("preadv2 %zd %s\n", preadv2(data, &into, 1, 0, 0), in);
  printf("preadv2 flag %s\n", err(preadv2(data, &into, 1, 0, 0x1000)));
  printf("position %ld\n", (long)lseek(data, 0, SEEK_CUR));
  printf("fsync all"); sync(); printf(" syncfs %s\n", err(syncfs(data)));
  printf("sync_file_range %s\n", err(sync_file_range(data, 0, 0, SYNC_FILE_RANGE_WRITE)));
  printf("sync_file_range bad %s\n", err(sync_file_range(data, 0, 0, 1000)));
  printf("readahead %s\n", err(readahead(data, 0, 100)));
  printf("fadvise %d %d\n", posix_fadvise(data, 0, 0, POSIX_FADV_SEQUENTIAL), posix_fadvise(999, 0, 0, 0) == EBADF);
  printf("done %s\n", err(0));
  return 0;
}
