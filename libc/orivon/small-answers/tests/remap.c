// linux: no, Linux remaps shared memory that here is one address for both its views
// covers: f:remap_file_pages
// In a program that shares memory between processes, remap_file_pages is refused with EINVAL and the mapping stays.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

static void try(const char *label, char *map, long page) {
  for (int i = 0; i < 4; i++) map[i * page] = 'a' + i;
  int got = remap_file_pages(map, page, 0, 2 * page / sysconf(_SC_PAGESIZE), 0);
  printf("%s: %d %s\n", label, got, got ? strerror(errno) : "");
  printf("%s reads %c%c%c%c\n", label, map[0], map[page], map[2 * page], map[3 * page]);
  if (got) return;
  map[0] = 'z';
  printf("%s written through: %c\n", label, map[2 * page]);
}

__attribute__((export_name("__orivon_shared_always"))) void __orivon_shared_always(void) {}

int main(void) {
  long page = sysconf(_SC_PAGESIZE);
  // Linux's page here is the size asked for: what a program built for Orivon calls a page is 64 KiB.
  if (page < 65536) page = 65536;
  char *anonymous = mmap(0, 4 * page, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  try("anonymous", anonymous, page);
  int fd = open("r", O_RDWR | O_CREAT | O_TRUNC, 0600);
  ftruncate(fd, 4 * page);
  char *file = mmap(0, 4 * page, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  try("file", file, page);
  char *own = mmap(0, 4 * page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  int refused = remap_file_pages(own, page, 0, 1, 0);
  printf("private: %d %s\n", refused, strerror(errno));
  unlink("r");
  return 0;
}
