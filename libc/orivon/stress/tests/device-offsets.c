// The offset of a read or write of /dev/zero, /dev/full, /dev/null and /dev/urandom means nothing, however large it is.
// build: fork
// covers: p:/dev/zero f:pread f:pwrite
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <sys/uio.h>
static const char *e(long r) { return r < 0 ? strerror(errno) : "ok"; }
int main(void) {
  const char *dev[] = {"/dev/zero", "/dev/full", "/dev/null", "/dev/urandom"};
  for (int i = 0; i < 4; i++) {
    int fd = open(dev[i], O_RDWR);
    char b[8];
    long long offs[] = {0, 1LL << 40, 1LL << 53, 1LL << 62, 0x7fffffffffff0000LL};
    for (int k = 0; k < 5; k++) {
      long long at = lseek(fd, offs[k], SEEK_SET);
      int at_ok = at >= 0;
      ssize_t r = read(fd, b, 8), p = pread(fd, b, 8, offs[k]);
      printf("%s %d: lseek %d read %zd %s", dev[i], k, at_ok, r, e(r));
      printf(" pread %zd %s", p, e(p));
      ssize_t w = write(fd, "x", 1); printf(" write %zd %s", w, e(w));
      w = pwrite(fd, "x", 1, offs[k]); printf(" pwrite %zd %s\n", w, e(w));
    }
    close(fd);
  }
  return 0;
}
