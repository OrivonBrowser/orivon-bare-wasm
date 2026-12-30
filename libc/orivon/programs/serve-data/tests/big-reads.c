// One read or write of many megabytes on a regular file is answered whole, as Linux answers it: a database reads a block in
// one pread and takes a shorter answer for a torn file.
// covers: f:pread f:preadv f:pwrite f:read f:write
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/uio.h>
#include <unistd.h>
#define BIG (10 * 1000 * 1000)
int main(void) {
  char *a = malloc(BIG), *b = malloc(BIG);
  memset(a, 'x', BIG);
  int fd = open("big", O_RDWR | O_CREAT | O_TRUNC, 0600);
  printf("write %d\n", write(fd, a, BIG) == BIG);
  printf("pread %d\n", pread(fd, b, BIG, 0) == BIG);
  printf("same %d\n", memcmp(a, b, BIG) == 0);
  lseek(fd, 0, SEEK_SET);
  printf("read %d\n", read(fd, b, BIG) == BIG);
  printf("pwrite %d\n", pwrite(fd, a, BIG, 100) == BIG);
  struct iovec v[2] = {{b, BIG / 2}, {b + BIG / 2, BIG / 2}};
  printf("preadv %d\n", preadv(fd, v, 2, 0) == BIG);
  unlink("big");
  return 0;
}
