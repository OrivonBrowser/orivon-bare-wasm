// struct dirent: what readdir, scandir and getdents fill, read by name, type, offset and record length, and a raw
// getdents64 read through a program's own declaration of the kernel's record, as man 2 getdents shows it.
// covers: f:chdir
#define _GNU_SOURCE
#include <dirent.h>
#include <fcntl.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

struct raw {
  uint64_t d_ino;
  int64_t d_off;
  unsigned short d_reclen;
  unsigned char d_type;
  char d_name[];
};

static int ours(const struct dirent *entry) { return entry->d_name[0] != '.'; }

int main(void) {
  if (chdir("/tmp") != 0) return 1;
  unlink("layout/file"); rmdir("layout/folder"); rmdir("layout");
  mkdir("layout", 0755);
  mkdir("layout/folder", 0755);
  close(open("layout/file", O_CREAT | O_WRONLY, 0644));

  DIR *dir = opendir("layout");
  struct dirent *entry;
  int named = 0, whole = 0;
  while ((entry = readdir(dir))) {
    if (entry->d_name[0] == '.') continue;
    if (strcmp(entry->d_name, "file") == 0) named += entry->d_type == DT_REG;
    if (strcmp(entry->d_name, "folder") == 0) named += entry->d_type == DT_DIR;
    struct dirent copy;
    memcpy(&copy, entry, sizeof copy);
    whole += copy.d_reclen > offsetof(struct dirent, d_name) && strcmp(copy.d_name, entry->d_name) == 0;
  }
  printf("readdir named %d whole %d\n", named, whole);
  closedir(dir);

  struct dirent **list;
  int count = scandir("layout", &list, ours, alphasort);
  printf("scandir %d %s %s\n", count, list[0]->d_name, list[1]->d_name);

  int fd = open("layout", O_RDONLY | O_DIRECTORY);
  _Alignas(8) char buffer[4096];
  long got = syscall(SYS_getdents64, fd, buffer, sizeof buffer);
  int records = 0, types = 0;
  for (long at = 0; at < got;) {
    struct raw *record = (struct raw *)(buffer + at);
    if (record->d_name[0] != '.') {
      records++;
      types += record->d_type == (strcmp(record->d_name, "file") == 0 ? DT_REG : DT_DIR);
    }
    at += record->d_reclen;
  }
  printf("getdents64 %d types %d\n", records, types);
  return 0;
}
