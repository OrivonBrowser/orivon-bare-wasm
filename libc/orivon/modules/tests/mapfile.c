// Mapping files: what the descriptor has to be open for, and many mappings of one file costing no descriptors.
// covers: f:mmap f:open f:remap_file_pages
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

static void try(const char *what, int fd, int prot, int flags) {
  void *p = mmap(0, 100, prot, flags, fd, 0);
  printf("%s: %s\n", what, p != MAP_FAILED ? "mapped" : errno == EACCES ? "EACCES" : errno == EBADF ? "EBADF" : "other");
}

int main(void) {
  setvbuf(stdout, 0, _IONBF, 0);
  int fd = open("f", O_CREAT | O_RDWR | O_TRUNC, 0644);
  write(fd, "0123456789", 10);
  int reading = open("f", O_RDONLY), writing = open("f", O_WRONLY), appending = open("f", O_RDWR | O_APPEND);
  try("read only, shared write", reading, PROT_READ | PROT_WRITE, MAP_SHARED);
  try("read only, private write", reading, PROT_READ | PROT_WRITE, MAP_PRIVATE);
  try("read only, shared read", reading, PROT_READ, MAP_SHARED);
  try("write only", writing, PROT_WRITE, MAP_SHARED);
  try("append, shared write", appending, PROT_WRITE, MAP_SHARED);
  try("no descriptor", 1000, PROT_READ, MAP_PRIVATE);
  int mapped = 0;
  for (int i = 0; i < 1500; i++) {
    char *p = mmap(0, 10, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (p == MAP_FAILED) break;
    mapped++;
    if (i % 2) munmap(p, 10);
  }
  printf("mapped many times: %d\n", mapped >= 500);
  printf("open still works: %d\n", open("f", O_RDONLY) >= 0);
  size_t page = sysconf(_SC_PAGESIZE);
  int pages = open("p", O_CREAT | O_RDWR | O_TRUNC, 0644);
  for (int i = 0; i < 3; i++) pwrite(pages, i == 0 ? "A" : i == 1 ? "B" : "C", 1, i * page);
  ftruncate(pages, 3 * page);
  char *view = mmap(0, 2 * page, PROT_READ | PROT_WRITE, MAP_SHARED, pages, 0);
  printf("pages: %c %c\n", view[0], view[page]);
  int remapped = remap_file_pages(view + page, page, 0, 2, 0);
  printf("remapped: %d, now %c %c\n", remapped, view[0], view[page]);
  view[page] = 'Z';
  msync(view, 2 * page, MS_SYNC);
  char got = 0;
  pread(pages, &got, 1, 2 * page);
  printf("written where it was put: %c\n", got);
  printf("of a private mapping: %d\n", remap_file_pages(mmap(0, page, PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0), page, 0, 0, 0) == -1 && errno == EINVAL);
  return 0;
}
