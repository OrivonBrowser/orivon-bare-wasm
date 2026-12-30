// Files past 2 and 4 GiB: sizes, offsets and holes, and the same numbers through every call that takes one.
// covers: f:lseek f:pread f:pwrite f:ftruncate f:truncate f:fstat o:O_LARGEFILE
// limit: 90
#include "t.h"
#include <sys/uio.h>

int main(void) {
  char b[16] = {0};
  struct stat s;
  int fd = open("big", O_RDWR | O_CREAT | O_TRUNC | O_LARGEFILE, 0644);
  long long two = 1LL << 31, four = 1LL << 32;
  CK("sizeof off_t", sizeof(off_t));
  CK("ftruncate 3GiB", ftruncate(fd, two + 100));
  CK("size", size_of("big"));
  CK("pwrite across 2GiB", pwrite(fd, "abcdef", 6, two - 3));
  CK("pread across", pread(fd, b, 6, two - 3)); printf("  %.6s\n", b);
  CK("lseek", lseek(fd, two + 1, SEEK_SET));
  CK("read", read(fd, b, 2)); printf("  %.2s\n", b);
  CK("lseek cur", lseek(fd, 0, SEEK_CUR));
  CK("pwrite past 4GiB", pwrite(fd, "WXYZ", 4, four + 7));
  CK("size", size_of("big"));
  memset(b, 0, sizeof b);
  CK("pread there", pread(fd, b, 8, four + 7)); printf("  %.4s\n", b);
  CK("pread below wraps nowhere", pread(fd, b, 4, 7)); printf("  %d %d %d %d\n", b[0], b[1], b[2], b[3]);
  CK("lseek end", lseek(fd, 0, SEEK_END));
  CK("lseek end -4", lseek(fd, -4, SEEK_END));
  struct iovec v = {b, 4};
  memset(b, 0, sizeof b);
  CK("readv", readv(fd, &v, 1)); printf("  %.4s\n", b);
  CK("preadv", preadv(fd, &v, 1, four + 7)); printf("  %.4s\n", b);
  CK("write at offset past 4GiB", write(fd, "tail", 4));
  CK("size", size_of("big"));
  CK("fstat", fstat(fd, &s)); printf("  %lld\n", (long long)s.st_size);
  int a = open("big", O_WRONLY | O_APPEND);
  CK("append", write(a, "end", 3));
  CK("append offset", lseek(a, 0, SEEK_CUR));
  CK("ftruncate to 4GiB+1", ftruncate(fd, four + 1));
  CK("size", size_of("big"));
  CK("truncate 6GiB", truncate("big", 6LL << 30));
  CK("size", size_of("big"));
  CK("pread the gap", pread(fd, b, 4, 5LL << 30)); printf("  %d %d\n", b[0], b[3]);
  CK("truncate 5", truncate("big", 5));
  CK("size", size_of("big"));
  CK("lseek huge", lseek(fd, 1LL << 40, SEEK_SET));
  CK("read there", read(fd, b, 1));
  unlink("big");
  return 0;
}
