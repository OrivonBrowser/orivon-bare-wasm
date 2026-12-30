// build: fork
// A file mapped shared through a descriptor that only reads it, before any thread, and then one that is written and shared
// with a child: both as on Linux. The first lies in the program's own memory: reading a file does not move the program to
// the arena, which would compile it a second time.
// covers: f:fork f:ftruncate f:munmap f:write
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#define SAY(x) printf("%s %d\n", #x, (int)(x))
#ifdef __wasm__
#define OWN(p) ((unsigned long)(p) < __builtin_wasm_memory_size(0) * 65536ul)
#else
#define OWN(p) 1
#endif
int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  int fd = open("r", O_WRONLY | O_CREAT | O_TRUNC, 0644);
  SAY(write(fd, "read by mapping", 16));
  close(fd);
  fd = open("r", O_RDONLY);
  const char *read_only = mmap(NULL, 4096, PROT_READ, MAP_SHARED, fd, 0);
  SAY(read_only != MAP_FAILED);
  SAY(OWN(read_only));
  printf("%s\n", read_only);
  int w = open("w", O_RDWR | O_CREAT | O_TRUNC, 0644);
  SAY(ftruncate(w, 4096));
  char *shared = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, w, 0);
  SAY(shared != MAP_FAILED);
  if (fork() == 0) { strcpy(shared, "from the child"); _exit(0); }
  wait(NULL);
  printf("%s\n", shared);
  printf("%s\n", read_only);
  SAY(munmap((void *)read_only, 4096));
  return 0;
}
