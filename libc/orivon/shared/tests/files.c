// build: fork
// covers: f:fcntl f:fork f:fstat f:ftruncate f:mmap f:msync f:munmap f:pread f:shm_unlink
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#define SAY(x) printf("%s %d\n", #x, (int)(x))
static void seen(int fd, const char *what) { char b[32] = {0}; pread(fd, b, 16, 0); printf("%s: %.16s\n", what, b); }
static void shared(const char *name, int fd) {
  printf("--- %s\n", name);
  ftruncate(fd, 8192);
  pwrite(fd, "in the file", 12, 0);
  char *a = mmap(NULL, 8192, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  SAY(a != MAP_FAILED);
  printf("mapped: %s\n", a);
  char *b = mmap(NULL, 8192, PROT_READ, MAP_SHARED, fd, 0);
  strcpy(a, "through memory");
  printf("second view: %s\n", b);
  seen(fd, "read before msync");
  pwrite(fd, "through a write", 16, 0);
  printf("memory after write: %s\n", a);
  if (fork() == 0) { strcpy(a, "from the child"); _exit(0); }
  wait(NULL);
  printf("parent: %s\n", a);
  SAY(ftruncate(fd, 100000));
  SAY(msync(a, 8192, MS_SYNC));
  seen(fd, "after msync");
  SAY(ftruncate(fd, 4));
  SAY(a[0] == 'f' && a[4] == 0);
  struct stat st; fstat(fd, &st); SAY(st.st_size);
  SAY(munmap(a, 8192)); SAY(munmap(b, 8192));
}
int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  shared("file", open("f", O_RDWR | O_CREAT | O_TRUNC, 0644));
  int shm = shm_open("/orivon-test", O_RDWR | O_CREAT | O_EXCL, 0600);
  SAY(shm >= 0);
  shared("shm_open", shm);
  SAY(shm_unlink("/orivon-test"));
  shared("memfd", memfd_create("m", 0));
  int fd = open("f", O_RDWR);
  ftruncate(fd, 65536);
  char *c = mmap(NULL, 65536, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  strcpy(c, "left to exit");
  if (fork() == 0) { strcpy(c, "written by a gone child"); _exit(0); }
  wait(NULL);
  close(fd);
  printf("after close: %s\n", c);
  munmap(c, 65536);
  usleep(100000);
  fd = open("f", O_RDONLY); seen(fd, "file after munmap");
  SAY(mmap(NULL, 4096, PROT_WRITE, MAP_SHARED, fd, 0) == MAP_FAILED && errno == EACCES);
  for (int seal = F_SEAL_WRITE; seal <= F_SEAL_FUTURE_WRITE; seal <<= 1) {
    int sealed = memfd_create("s", MFD_ALLOW_SEALING);
    ftruncate(sealed, 4096);
    SAY(fcntl(sealed, F_ADD_SEALS, seal));
    SAY(mmap(NULL, 4096, PROT_WRITE, MAP_SHARED, sealed, 0) == MAP_FAILED && errno == EPERM);
    SAY(mmap(NULL, 4096, PROT_READ, MAP_SHARED, sealed, 0) != MAP_FAILED);
    SAY(mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE, sealed, 0) != MAP_FAILED);
  }
  return 0;
}
