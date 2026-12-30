// A file of 2 GiB and more written for real, a megabyte at a time, and read back.
// covers: f:write f:read
// limit: 240
#include "t.h"

int main(void) {
  static unsigned char block[1 << 20];
  int fd = open("real", O_RDWR | O_CREAT | O_TRUNC, 0644);
  int mib = 2100, done = 0;
  for (int i = 0; i < mib; i++) {
    memset(block, i % 251, sizeof block);
    if (write(fd, block, sizeof block) != sizeof block) { printf("write stopped at %d MiB: %s\n", i, en(errno)); break; }
    done++;
  }
  printf("wrote %d MiB\n", done);
  CK("size", size_of("real"));
  int wrong = 0;
  lseek(fd, 0, SEEK_SET);
  for (int i = 0; i < done; i++) {
    if (read(fd, block, sizeof block) != sizeof block) { printf("read stopped at %d: %s\n", i, en(errno)); break; }
    if (block[0] != i % 251 || block[sizeof block - 1] != i % 251) wrong++;
  }
  printf("wrong blocks %d\n", wrong);
  close(fd);
  CK("unlink", unlink("real"));
  return 0;
}
