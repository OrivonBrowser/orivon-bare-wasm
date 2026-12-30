// build: eh
// An anonymous MAP_FIXED mapping over a file's only mapping and the free pages behind it is one mapping: nothing else gets its pages.
// covers: f:mmap f:munmap
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

int main(void) {
  size_t page = sysconf(_SC_PAGESIZE);
  int fd = open("behind", O_RDWR | O_CREAT | O_TRUNC, 0600);
  ftruncate(fd, page);
  void *hint = 0;
#ifndef __wasm__
  // Where the pages behind are known to be free.
  hint = mmap(0, 16 * page, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  munmap(hint, 16 * page);
#endif
  char *file = mmap(hint, page, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  printf("mapped %d\n", file != MAP_FAILED);
  file[0] = 'f';
  char *over = mmap(file, 2 * page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
  printf("over %d zero %d %d\n", over == file, over[0], over[page]);
  memset(over, 'o', 2 * page);
  char *others[40];
  for (int i = 0; i < 40; i++) {
    others[i] = mmap(0, page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    memset(others[i], 'x', page);
  }
  size_t kept = 0;
  for (size_t i = 0; i < 2 * page; i++) kept += over[i] == 'o';
  printf("kept %d\n", kept == 2 * page);
  char c;
  pread(fd, &c, 1, 0);
  printf("file %c\n", c);
  for (int i = 0; i < 40; i++) munmap(others[i], page);
  printf("unmap %d\n", munmap(over, 2 * page));
  unlink("behind");
}
