// Holes, reserving space, exchanging two names, and what a program asks of the file system itself.
// build: eh
// covers: f:fallocate f:fstatvfs f:lseek f:renameat2 f:statfs f:statvfs
#define _GNU_SOURCE
#include "errname.h"
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statfs.h>
#include <sys/statvfs.h>
#include <unistd.h>

static const char *err(long result) { return result < 0 ? errname(errno) : "ok"; }

static void show(const char *path) {
  int fd = open(path, O_RDONLY);
  unsigned char buf[64];
  ssize_t n = read(fd, buf, sizeof buf);
  printf("%s %zd:", path, n);
  for (ssize_t i = 0; i < n; i++) printf("%c", buf[i] ? buf[i] : '.');
  printf("\n");
  close(fd);
}

int main(void) {
  chdir("/tmp");
  int fd = open("space", O_CREAT | O_TRUNC | O_RDWR, 0644);
  write(fd, "abcdefghij", 10);
  long hole = lseek(fd, 3, SEEK_HOLE);
  long data = lseek(fd, 3, SEEK_DATA);
  printf("data %ld hole %ld\n", data, hole);
  printf("position %ld\n", (long)lseek(fd, 0, SEEK_CUR));
  printf("data past %s\n", err(lseek(fd, 10, SEEK_DATA)));
  printf("hole past %s\n", err(lseek(fd, 100, SEEK_HOLE)));
  printf("negative %s\n", err(lseek(fd, -1, SEEK_DATA)));
  printf("keep size %s\n", err(fallocate(fd, FALLOC_FL_KEEP_SIZE, 0, 100)));
  printf("zero %s\n", err(fallocate(fd, FALLOC_FL_ZERO_RANGE, 2, 3)));
  show("space");
  printf("zero keep %s\n", err(fallocate(fd, FALLOC_FL_ZERO_RANGE | FALLOC_FL_KEEP_SIZE, 8, 10)));
  show("space");
  printf("zero past %s\n", err(fallocate(fd, FALLOC_FL_ZERO_RANGE, 8, 4)));
  show("space");
  printf("extend %s\n", err(fallocate(fd, 0, 0, 14)));
  show("space");
  printf("bad %s %s\n", err(fallocate(fd, 0, 0, 0)), err(fallocate(fd, 0x80, 0, 1)));

  int a = open("one", O_CREAT | O_TRUNC | O_WRONLY, 0644), b = open("two", O_CREAT | O_TRUNC | O_WRONLY, 0644);
  write(a, "first", 5);
  write(b, "second", 6);
  close(a); close(b);
  printf("exchange %s\n", err(renameat2(AT_FDCWD, "one", AT_FDCWD, "two", RENAME_EXCHANGE)));
  show("one");
  show("two");
  printf("exchange missing %s\n", err(renameat2(AT_FDCWD, "one", AT_FDCWD, "none", RENAME_EXCHANGE)));
  show("one");
  printf("noreplace %s\n", err(renameat2(AT_FDCWD, "one", AT_FDCWD, "two", RENAME_NOREPLACE)));
  unlink("one"); unlink("two"); unlink("space");

  struct statfs fs;
  struct statvfs vfs;
  printf("statfs %s", err(statfs("/tmp", &fs)));
  printf(" names %ld blocks %d free %d\n", (long)fs.f_namelen, fs.f_blocks > 0, fs.f_bavail <= fs.f_blocks);
  printf("statvfs %s", err(statvfs(".", &vfs)));
  printf(" namemax %ld bsize %d\n", (long)vfs.f_namemax, vfs.f_bsize > 0);
  printf("fstatvfs %s\n", err(fstatvfs(fd, &vfs)));
  statfs("/proc", &fs);
  printf("proc %lx\n", (unsigned long)fs.f_type);
  statfs("/dev/shm", &fs);
  printf("shm %lx\n", (unsigned long)fs.f_type);
  printf("missing %s\n", err(statfs("/tmp/none", &fs)));
  return 0;
}
