// build: fork
// covers: f:fchmod f:fstat f:ftruncate f:mmap f:msync f:shm_open f:shm_unlink f:stat
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#define SAY(x) printf("%s %d\n", #x, (int)(x))
int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  umask(022);
  struct stat st;
  shm_unlink("/orivon-perm");
  int fd = shm_open("/orivon-perm", O_RDWR | O_CREAT | O_EXCL, 0400);
  SAY(fd >= 0);
  SAY(ftruncate(fd, 4096));
  SAY(fstat(fd, &st)); SAY((st.st_mode & 0777) == 0400);
  char *a = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  SAY(a != MAP_FAILED);
  if (a != MAP_FAILED) strcpy(a, "made read only, written by its maker");
  SAY(shm_open("/orivon-perm", O_RDWR, 0) == -1 && errno == EACCES);
  int ro = shm_open("/orivon-perm", O_RDONLY, 0);
  SAY(ro >= 0);
  SAY(mmap(NULL, 4096, PROT_WRITE, MAP_SHARED, ro, 0) == MAP_FAILED && errno == EACCES);
  char *b = mmap(NULL, 4096, PROT_READ, MAP_SHARED, ro, 0);
  SAY(b != MAP_FAILED && !strncmp(b, "made", 4));
  SAY(fchmod(fd, 0600)); SAY(stat("/dev/shm/orivon-perm", &st)); SAY((st.st_mode & 0777) == 0600);
  SAY(shm_open("/orivon-perm", O_RDWR, 0) >= 0);
  SAY(msync(a, 4096, MS_SYNC | MS_INVALIDATE));
  SAY(msync(a, 4096, MS_INVALIDATE));
  SAY(msync(a, 4096, MS_ASYNC | MS_SYNC) == -1 && errno == EINVAL);
  SAY(shm_unlink("/orivon-perm"));
  return 0;
}
