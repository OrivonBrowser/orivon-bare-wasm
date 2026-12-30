// build: eh
// covers: f:lseek f:fseek
// lseek and fseek with a whence that is none of SEEK_SET, SEEK_CUR, SEEK_END, SEEK_DATA, SEEK_HOLE fail with EINVAL and
// leave the position.
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main(void) {
  FILE *f = fopen("s.tmp", "w+");
  fputs("0123456789", f);
  fflush(f);
  int fd = fileno(f);
  lseek(fd, 4, SEEK_SET);
  int whences[] = { 5, 100, 512, -1, 1 << 20 };
  for (int i = 0; i < 5; i++) {
    errno = 0;
    off_t r = lseek(fd, 0, whences[i]);
    printf("lseek whence %d: %lld %s, at %lld\n", whences[i], (long long)r, r < 0 ? strerror(errno) : "-", (long long)lseek(fd, 0, SEEK_CUR));
  }
  fseek(f, 4, SEEK_SET);
  for (int i = 0; i < 5; i++) {
    errno = 0;
    int r = fseek(f, 0, whences[i]);
    printf("fseek whence %d: %d %s, at %ld\n", whences[i], r, r ? strerror(errno) : "-", ftell(f));
  }
  unlink("s.tmp");
  return 0;
}
