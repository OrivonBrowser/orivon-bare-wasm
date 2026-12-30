// build: fork
// /proc/self/maps for what a program mapped shared: the addresses, the permissions, the place in the file and the name.
// covers: f:ftruncate f:sscanf
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

// The line that starts at `at`: its permissions, offset, whether it has an inode, and the end of its name.
static void line_of(const void *at, const char *what) {
  char line[512], perms[8] = "", name[256] = "";
  unsigned long long from, to, offset = 0, inode = 0;
  unsigned major, minor;
  FILE *file = fopen("/proc/self/maps", "r");
  while (file && fgets(line, sizeof line, file)) {
    name[0] = 0;
    if (sscanf(line, "%llx-%llx %7s %llx %x:%x %llu %255[^\n]", &from, &to, perms, &offset, &major, &minor, &inode, name) < 7) continue;
    if (from != (unsigned long long)(unsigned long)at) continue;
    const char *end = strrchr(name, '/');
    printf("%s: %s offset %llu, inode %d, %s\n", what, perms, offset, inode != 0, end ? end + 1 : name);
    fclose(file);
    return;
  }
  if (file) fclose(file);
  printf("%s: not listed\n", what);
}

int main(void) {
  int fd = open("mapped-file", O_RDWR | O_CREAT | O_TRUNC, 0600);
  if (ftruncate(fd, 4 * 65536)) return 1;
  char *whole = mmap(0, 65536, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  char *part = mmap(0, 65536, PROT_READ, MAP_SHARED, fd, 2 * 65536);
  char *none = mmap(0, 65536, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  line_of(whole, "written");
  line_of(part, "read only");
  line_of(none, "anonymous");
  munmap(part, 65536);
  line_of(part, "unmapped");
  return 0;
}
