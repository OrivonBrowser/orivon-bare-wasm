// A memory file sealed against writing is not mapped to be written through, and is still mapped to be read.
// covers: f:fcntl f:ftruncate
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

static const char *map(int fd, int prot, int flags) {
  errno = 0;
  void *at = mmap(0, 4096, prot, flags, fd, 0);
  if (at != MAP_FAILED) return "mapped";
  return errno == EPERM ? "EPERM" : strerror(errno);
}

static void all(int fd) {
  printf("shared write %s\n", map(fd, PROT_READ | PROT_WRITE, MAP_SHARED));
  printf("shared read %s\n", map(fd, PROT_READ, MAP_SHARED));
  printf("private write %s\n", map(fd, PROT_READ | PROT_WRITE, MAP_PRIVATE));
}

int main(void) {
  int fd = memfd_create("sealed", MFD_ALLOW_SEALING);
  printf("made %d\n", fd >= 0 && ftruncate(fd, 4096) == 0);
  errno = 0;
  printf("shared write %s, errno %d\n", map(fd, PROT_READ | PROT_WRITE, MAP_SHARED), errno);
  printf("sealed %d\n", fcntl(fd, F_ADD_SEALS, F_SEAL_FUTURE_WRITE));
  all(fd);
  return 0;
}
