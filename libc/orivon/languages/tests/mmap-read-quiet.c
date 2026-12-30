// build: eh
// covers: f:mmap
// A file mapped shared and only to be read (as PHP's readfile does) writes nothing on stderr, and shows what write() then
// puts in the file.
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

int main(void) {
  int fd = open("m.tmp", O_RDWR | O_CREAT | O_TRUNC, 0644);
  write(fd, "0123456789", 10);
  int back[2];
  pipe(back);
  int err = dup(2);
  dup2(back[1], 2);
  char *map = mmap(0, 10, PROT_READ, MAP_SHARED, fd, 0);
  dup2(err, 2);
  close(back[1]);
  char said[256];
  ssize_t n = read(back[0], said, sizeof said);
  printf("mapped: %d, on stderr: %zd bytes\n", map != MAP_FAILED, n);
  printf("first: %.10s\n", map);
  pwrite(fd, "ABCDE", 5, 0);
  printf("after write: %.10s\n", map);
  munmap(map, 10);
  unlink("m.tmp");
  return 0;
}
