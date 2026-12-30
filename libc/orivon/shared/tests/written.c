// build: eh
// A file mapped shared shows what the program then writes to it, as a database that maps its file to read and writes it
// with pwrite counts on.
// covers: f:ftruncate f:msync f:pwrite f:pwritev f:write f:writev
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/uio.h>
#include <unistd.h>

#define SIZE (64 * 1024)

static void show(const char *what, const char *at) { printf("%s: %.8s\n", what, at); }

int main(void) {
  int fd = open("written.bin", O_RDWR | O_CREAT | O_TRUNC, 0600);
  if (fd < 0 || ftruncate(fd, 4096)) return 1;
  const char *map = mmap(0, SIZE, PROT_READ, MAP_SHARED, fd, 0);
  if (map == MAP_FAILED) return 1;

  if (pwrite(fd, "pwrite..", 8, 100) != 8) return 1;
  show("pwrite", map + 100);

  lseek(fd, 200, SEEK_SET);
  if (write(fd, "write...", 8) != 8) return 1;
  show("write", map + 200);

  struct iovec two[2] = {{"writ", 4}, {"ev..", 4}};
  if (writev(fd, two, 2) != 8) return 1;
  show("writev goes on", map + 208);

  struct iovec more[2] = {{"pwri", 4}, {"tev.", 4}};
  if (pwritev(fd, more, 2, 300) != 8) return 1;
  show("pwritev", map + 300);

  if (pwrite(fd, "grown...", 8, 20000) != 8) return 1;
  show("past the old end", map + 20000);

  int again = open("written.bin", O_WRONLY | O_APPEND);
  if (write(again, "append..", 8) != 8) return 1;
  show("appended by another descriptor", map + 20008);

  const char *later = mmap(0, 4096, PROT_READ, MAP_SHARED, fd, 0);
  if (pwrite(fd, "both....", 8, 400) != 8) return 1;
  show("first view", map + 400);
  show("second view", later + 400);

  int other = open("other.bin", O_RDWR | O_CREAT | O_TRUNC, 0600);
  if (pwrite(other, "elsewhere", 9, 100) != 9) return 1;
  show("another file is not this one", map + 100);

  char *rw = mmap(0, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  if (rw == MAP_FAILED) return 1;
  memcpy(rw + 500, "stored..", 8);
  if (pwrite(fd, "after...", 8, 600) != 8) return 1;
  if (msync(rw, 4096, MS_SYNC)) return 1;
  char back[9] = {0};
  pread(fd, back, 8, 500);
  printf("stored, then msync: %s\n", back);
  pread(fd, back, 8, 600);
  printf("written beside it: %s\n", back);
  return 0;
}
