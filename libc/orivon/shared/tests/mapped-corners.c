// What a shared mapping of a file is held by, how far it reaches and what mprotect decides.
// covers: f:mprotect f:munmap f:open
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#define P 65536
static char *map(int fd, int pages, int at, int prot) { return mmap(0, pages * P, prot, MAP_SHARED, fd, at * P); }
static int made(const char *name, int pages) { int fd = open(name, O_RDWR | O_CREAT | O_TRUNC, 0644); ftruncate(fd, pages * P); return fd; }
static const char *read_at(int fd, long at) { static char b[4][16]; static int n; char *t = b[n++ % 4]; memset(t, 0, 16); pread(fd, t, 15, at); return t; }

int main(void) {
  struct stat st;
  int fd = made("held", 1);
  char *m = map(fd, 1, 0, PROT_READ | PROT_WRITE);
  strcpy(m, "mapped");
  closefrom(3);
  int other = made("other", 0);
  write(other, "other", 6);
  while (dup(other) < 520) continue;
  munmap(m, P);
  printf("closed below it: the other file holds %s, its own %s\n", read_at(other, 0), read_at(open("held", O_RDONLY), 0));
  closefrom(3);

  fd = made("cut", 4);
  m = map(fd, 4, 0, PROT_READ | PROT_WRITE);
  strcpy(m, "kept");
  ftruncate(fd, 100);
  munmap(m, 4 * P);
  fstat(fd, &st);
  printf("cut below it: %lld bytes, %s\n", (long long)st.st_size, read_at(fd, 0));

  fd = made("protected", 2);
  m = map(fd, 2, 0, PROT_READ);
  pwrite(fd, "written", 7, 0);
  printf("a read-only mapping shows %s\n", m);
  printf("made writable: %d\n", mprotect(m, 2 * P, PROT_READ | PROT_WRITE));
  strcpy(m + P, "stored");
  printf("in the file: %s\n", read_at(fd, P));
  strcpy(m, "before");
  mprotect(m, P, PROT_READ);
  printf("and read-only again: %s\n", read_at(fd, 0));
  munmap(m, 2 * P);
  int reading = open("protected", O_RDONLY);
  char *r = map(reading, 1, 0, PROT_READ);
  int refused = mprotect(r, P, PROT_READ | PROT_WRITE);
  printf("writable through a descriptor that is not: %d %s\n", refused, refused ? strerror(errno) : "");

  fd = made("parts", 4);
  m = map(fd, 4, 0, PROT_READ | PROT_WRITE);
  char *n = map(fd, 2, 1, PROT_READ | PROT_WRITE);
  strcpy(m + P, "one");
  strcpy(n + P, "two");
  printf("two mappings: %s %s\n", n, m + 2 * P);
  munmap(n, P);
  strcpy(m + P, "one again");
  munmap(m, 4 * P);
  strcpy(n + P, "two again");
  printf("one page left: %s, %s\n", read_at(fd, P), read_at(fd, 2 * P));
  char *whole = map(fd, 4, 0, PROT_READ | PROT_WRITE);
  strcpy(whole + 3 * P, "three");
  pread(fd, &st, 1, 0);
  char *grown = mremap(n + P, P, 2 * P, MREMAP_MAYMOVE);
  printf("grown over the next page: %s, %s\n", grown, grown + P);
  strcpy(grown + P, "three again");
  printf("in the file: %s\n", read_at(fd, 3 * P));

  fd = made("unlinked", 1);
  m = map(fd, 1, 0, PROT_READ | PROT_WRITE);
  unlink("unlinked");
  strcpy(m, "nameless");
  printf("a file with no name: %s, %d\n", read_at(fd, 0), munmap(m, P));
  return 0;
}
