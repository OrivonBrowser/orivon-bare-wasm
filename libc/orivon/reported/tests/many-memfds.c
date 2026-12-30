// build: fork
// limit: 60
// covers: f:memfd_create f:mmap f:munmap f:ftruncate
// Hundreds of memory files mapped, written, unmapped and mapped again, as a program with windows keeps its buffers: each keeps its bytes.
#define _GNU_SOURCE
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
enum { MANY = 400, SIZE = 1 << 18 };
int main(void) {
  static int fd[MANY];
  int made = 0, mapped = 0, kept = 0, again = 0, gone = 0;
  for (int i = 0; i < MANY; i++) {
    char name[16];
    snprintf(name, sizeof name, "b%d", i);
    fd[i] = memfd_create(name, MFD_CLOEXEC);
    made += fd[i] >= 0 && ftruncate(fd[i], SIZE) == 0;
    char *p = mmap(0, SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, fd[i], 0);
    if (p == MAP_FAILED) continue;
    mapped++;
    memset(p, i & 127, SIZE);
    gone += munmap(p, SIZE) == 0;
  }
  for (int i = 0; i < MANY; i++) {
    char b[4096], want[4096];
    memset(want, i & 127, sizeof want);
    kept += pread(fd[i], b, sizeof b, SIZE - sizeof b) == sizeof b && !memcmp(b, want, sizeof b);
    char *p = mmap(0, SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, fd[i], 0);
    if (p == MAP_FAILED) continue;
    again += p[0] == (i & 127) && p[SIZE - 1] == (i & 127);
    gone += munmap(p, SIZE) == 0;
    close(fd[i]);
  }
  printf("made %d, mapped %d, kept %d, mapped again %d, unmapped %d\n", made, mapped, kept, again, gone);
  return 0;
}
