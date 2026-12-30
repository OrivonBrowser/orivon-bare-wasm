// build: eh
// covers: o:MAP_SHARED
// A program that starts with shared memory maps a part of a file there, and once more at an address of its own: the two show the same,
// or the second is refused.
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#define P 65536
#define RW (PROT_READ | PROT_WRITE)
#ifdef __wasm__
__attribute__((export_name("__orivon_shared_always"))) void __orivon_shared_always(void) {}
#endif

static const char *judge(char *a, char *b, int write_a, int write_b) {
  if (a == MAP_FAILED) return "THE FIRST IS REFUSED";
  if (b == MAP_FAILED) return errno == ENOMEM ? "never wrong" : "ANOTHER ERRNO";
  if (write_a) { a[5]++; if (a[5] != b[5]) return "DIFFERS"; }
  if (write_b) { b[P + 7]++; if (a[P + 7] != b[P + 7]) return "DIFFERS"; }
  return "never wrong";
}

int main(void) {
  static const struct { const char *name; int a, b, fixed_first; } ways[] = {
    { "written there, read here", RW, PROT_READ, 0 }, { "read there, written here", PROT_READ, RW, 0 }, { "written in both", RW, RW, 0 },
    { "read there after it was written here", PROT_READ, RW, 1 }, { "written there after it was read here", RW, PROT_READ, 1 },
  };
  for (int i = 0; i < 5; i++) {
    char name[16];
    sprintf(name, "part-%d", i);
    int fd = open(name, O_RDWR | O_CREAT | O_TRUNC, 0644);
    ftruncate(fd, 2 * P);
    char *room = mmap(0, 2 * P, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0), *a, *b;
    if (!ways[i].fixed_first) a = mmap(0, 2 * P, ways[i].a, MAP_SHARED, fd, 0);
    b = mmap(room, 2 * P, ways[i].b, MAP_SHARED | MAP_FIXED, fd, 0);
    if (ways[i].fixed_first) a = b, b = mmap(0, 2 * P, ways[i].a, MAP_SHARED, fd, 0);
    printf("%s: %s\n", ways[i].name, ways[i].fixed_first ? judge(a, b, ways[i].b & PROT_WRITE, ways[i].a & PROT_WRITE) : judge(a, b, ways[i].a & PROT_WRITE, ways[i].b & PROT_WRITE));
    if (a != MAP_FAILED) munmap(a, 2 * P);
    if (b != MAP_FAILED) munmap(b, 2 * P);
    // Alone it is mapped, and what it stores is in the file.
    char got = 0;
    a = mmap(0, 2 * P, RW, MAP_SHARED, fd, 0);
    if (a != MAP_FAILED) a[9] = 'x';
    pread(fd, &got, 1, 9);
    printf("then alone: %c\n", got);
    close(fd);
  }
  return 0;
}
