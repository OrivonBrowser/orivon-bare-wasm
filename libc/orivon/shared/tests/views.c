// build: eh
// covers: f:munmap f:pread
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#define SAY(x) printf("%s %d\n", #x, (int)(x))
int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  int fd = open("v", O_RDWR | O_CREAT | O_TRUNC, 0644);
  ftruncate(fd, 200000);
  char *a = mmap(NULL, 200000, PROT_READ, MAP_SHARED, fd, 0);
  char *b = mmap(NULL, 200000, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  char *c = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 65536);
  strcpy(b + 65536, "one file");
  SAY(strcmp(a + 65536, "one file") == 0); SAY(strcmp(c, "one file") == 0);
  SAY(munmap(b, 200000)); SAY(munmap(c, 4096));
  printf("%s\n", a + 65536);
  SAY(munmap(a, 200000));
  char back[16] = {0}; pread(fd, back, 8, 65536); printf("%s\n", back);
  int *m = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  m[0] = 5; SAY(m[0]); SAY(munmap(m, 4096));
  return 0;
}
