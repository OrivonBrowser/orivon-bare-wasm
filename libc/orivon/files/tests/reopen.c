// A memory file opened again through /proc/self/fd reads from its own position, unlike a duplicate.
// covers: f:lseek f:write
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

int main(void) {
  int fd = memfd_create("note", MFD_ALLOW_SEALING);
  write(fd, "0123456789", 10);
  char path[64], out[16] = {0};
  snprintf(path, sizeof path, "/proc/self/fd/%d", fd);
  int again = open(path, O_RDONLY), copy = dup(fd);
  printf("positions: new %ld dup %ld\n", (long)lseek(again, 0, SEEK_CUR), (long)lseek(copy, 0, SEEK_CUR));
  read(again, out, 4);
  printf("read %s, first still at %ld\n", out, (long)lseek(fd, 0, SEEK_CUR));
  printf("write to the reader: %d\n", (int)write(again, "x", 1));
  int writer = open(path, O_WRONLY | O_APPEND);
  write(writer, "ab", 2);
  struct stat st;
  fstat(fd, &st);
  printf("size %ld, first at %ld\n", (long)st.st_size, (long)lseek(fd, 0, SEEK_CUR));
  return 0;
}
