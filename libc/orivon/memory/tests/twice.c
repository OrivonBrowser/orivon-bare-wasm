// build: eh
// covers: f:mmap f:munmap f:mremap f:mprotect f:memfd_create o:MAP_SHARED o:57
// limit: 60
// A part of a file mapped twice, in every way a program does it: whichever mapping is written, the other shows it, or the second is
// refused. Never two that differ in silence. Each line says which of the two; `same` counts as well as `refused`, so what is printed is
// that nothing differed, and what has to work on every system.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#define P 65536
#define RW (PROT_READ | PROT_WRITE)

static int memory; // whether the files are memfds
static int file(int pages) {
  static int n;
  char name[32];
  int fd;
  if (memory) fd = memfd_create("two", MFD_CLOEXEC);
  else sprintf(name, "two-%d", n++), fd = open(name, O_RDWR | O_CREAT | O_TRUNC, 0644);
  if (fd < 0 || ftruncate(fd, pages * P)) exit(2);
  return fd;
}

static char *room(int pages) {
  char *p = mmap(0, pages * P, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  if (p == MAP_FAILED) exit(3);
  return p;
}

// Both hold the same bytes of the file, `len` of them: stores through each that may be written have to be in the other at once.
static const char *judge(char *a, char *b, size_t len, int write_a, int write_b) {
  static int n;
  if (b == MAP_FAILED) return errno == ENOMEM ? "refused" : "refused with another errno";
  for (size_t at = 0; at < len; at += 5000) {
    if (write_a) { a[at] = ++n; if (b[at] != (char)n) return "DIFFERS"; }
    if (write_b) { b[at] = ++n; if (a[at] != (char)n) return "DIFFERS"; }
    if (a[at] != b[at]) return "DIFFERS";
  }
  return "same";
}
// What a program can go on from: either is right.
static void say(const char *what, const char *is) { printf("%s: %s\n", what, !strcmp(is, "same") || !strcmp(is, "refused") ? "never wrong" : is); }

static void *ring(void *seed) {
  // Eight at once, each with a file of its own.
  for (int i = 0; i < 40; i++) {
    int fd = memfd_create("ring", 0);
    ftruncate(fd, P);
    char *at = room(2);
    char *a = mmap(at, P, RW, MAP_SHARED | MAP_FIXED, fd, 0), *b = mmap(at + P, P, RW, MAP_SHARED | MAP_FIXED, fd, 0);
    if (a != at || (b != MAP_FAILED && b != at + P)) return "WRONG PLACE";
    if (b != MAP_FAILED) { memcpy(a + P - 3, "abcdef", 6); if (memcmp(a, "def", 3)) return "DIFFERS"; }
    else if (errno != ENOMEM) return "ANOTHER ERRNO";
    munmap(at, 2 * P);
    close(fd);
  }
  return NULL;
}

int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  for (memory = 0; memory < 2; memory++) {
    puts(memory ? "a memory file" : "a file");
    char *a, *b, *r;
    int fd = file(4);
    // The mirrored ring, by two fixed mappings.
    r = room(4);
    a = mmap(r, 2 * P, RW, MAP_SHARED | MAP_FIXED, fd, 0);
    b = mmap(r + 2 * P, 2 * P, RW, MAP_SHARED | MAP_FIXED, fd, 0);
    say("fixed beside itself", judge(a, b, 2 * P, 1, 1));
    a[1] = 'k';
    char got = 0;
    pread(fd, &got, 1, 1);
    printf("the first goes on: %c\n", got);
    munmap(r, 4 * P); close(fd);

    // By one long mapping whose second half is replaced (GNU Radio), and one made to be read whose second half is to be written (tcc).
    fd = file(4);
    a = mmap(0, 4 * P, RW, MAP_SHARED, fd, 0);
    memset(a + 2 * P, 'u', P);
    b = mmap(a + 2 * P, 2 * P, RW, MAP_SHARED | MAP_FIXED, fd, 0);
    if (b == MAP_FAILED) printf("the second half: %s\n", a[2 * P] == 'u' || errno ? "never wrong" : "");
    else say("the second half", judge(a, b, 2 * P, 1, 1));
    munmap(a, 4 * P); close(fd);
    fd = file(4);
    a = mmap(0, 4 * P, PROT_READ, MAP_SHARED, fd, 0);
    b = mmap(a + 2 * P, 2 * P, RW, MAP_SHARED | MAP_FIXED, fd, 0);
    say("read here, written there", judge(a, b, 2 * P, 0, 1));
    munmap(a, 4 * P); close(fd);
    fd = file(4);
    r = room(4);
    a = mmap(0, 2 * P, RW, MAP_SHARED, fd, 0);
    b = mmap(r, 2 * P, PROT_READ, MAP_SHARED | MAP_FIXED, fd, 0);
    say("written here, read there", judge(a, b, 2 * P, 1, 0));
    munmap(a, 2 * P); munmap(r, 4 * P); close(fd);

    // Only to be read, both: that works everywhere, and what is written to the file is in both.
    fd = file(4);
    pwrite(fd, "read", 4, P);
    r = room(4);
    a = mmap(r, 2 * P, PROT_READ, MAP_SHARED | MAP_FIXED, fd, 0);
    b = mmap(r + 2 * P, 2 * P, PROT_READ, MAP_SHARED | MAP_FIXED, fd, 0);
    printf("both read: %d %.4s %.4s\n", b == r + 2 * P, a + P, b + P);
    pwrite(fd, "news", 4, P);
    printf("and written by a call: %.4s %.4s\n", a + P, b + P);
    int failed = mprotect(b, 2 * P, RW);
    if (failed) printf("then one to be written: %s\n", errno == EACCES ? "never wrong" : "another errno");
    else say("then one to be written", judge(a, b, 2 * P, 0, 1));
    char *c = mmap(0, P, RW, MAP_SHARED, fd, P);
    if (c != MAP_FAILED && !failed) say("a third to be written", judge(a + P, c, P, 0, 1));
    else puts("a third to be written: never wrong");
    munmap(r, 4 * P); close(fd);

    // Mappings anywhere that overlap: these have to work.
    fd = file(4);
    a = mmap(0, 2 * P, RW, MAP_SHARED, fd, P);
    b = mmap(0, 4 * P, RW, MAP_SHARED, fd, 0);
    printf("one that reaches further, both ways: %s\n", judge(a, b + P, 2 * P, 1, 1));
    c = mmap(0, 2 * P, RW, MAP_SHARED, fd, 2 * P);
    printf("one that overlaps both: %s\n", judge(b + 2 * P, c, 2 * P, 1, 1));
    munmap(b, 4 * P);
    a[P] = 'o';
    printf("the others stay: %c\n", c[0]);
    munmap(a, 2 * P);
    c[P] = 'z';
    pread(fd, &got, 1, 3 * P);
    printf("and the last: %c %c\n", c[0], got);
    munmap(c, 2 * P); close(fd);

    // The file grows, and a longer mapping of it is made before the first is given back.
    fd = file(4);
    a = mmap(0, 4 * P, RW, MAP_SHARED, fd, 0);
    a[7] = 'g';
    ftruncate(fd, 8 * P);
    b = mmap(0, 8 * P, RW, MAP_SHARED, fd, 0);
    printf("grown: %s\n", b == MAP_FAILED ? strerror(errno) : judge(a, b, 4 * P, 1, 1));
    munmap(a, 4 * P);
    b[7 * P] = 'e';
    pread(fd, &got, 1, 7 * P);
    printf("its end: %c\n", got);
    b = mremap(b, 8 * P, 12 * P, MREMAP_MAYMOVE);
    printf("longer by mremap: %d\n", b != MAP_FAILED && b[7 * P] == 'e');
    munmap(b, 12 * P); close(fd);

    // One of two moved, onto a place of the program's.
    fd = file(4);
    r = room(2);
    a = mmap(0, 2 * P, RW, MAP_SHARED, fd, 0);
    b = mmap(0, 2 * P, RW, MAP_SHARED, fd, 0);
    c = mremap(b, 2 * P, 2 * P, MREMAP_MAYMOVE | MREMAP_FIXED, r);
    say("one of two moved", judge(a, c, 2 * P, 1, 1));
    if (c == MAP_FAILED) munmap(b, 2 * P);
    munmap(a, 2 * P); munmap(r, 2 * P); close(fd);
    // Alone, it moves.
    fd = file(4);
    r = room(2);
    a = mmap(0, 2 * P, RW, MAP_SHARED, fd, 0);
    strcpy(a + P, "moved");
    c = mremap(a, 2 * P, 2 * P, MREMAP_MAYMOVE | MREMAP_FIXED, r);
    printf("one alone moved: %d %s\n", c == r, c == r ? c + P : "");
    munmap(r, 2 * P); close(fd);

    // The older way to a ring.
    fd = file(4);
    a = mmap(0, 2 * P, RW, MAP_SHARED, fd, 0);
    failed = remap_file_pages(a + P, P, 0, 0, 0);
    if (failed) puts("by remap_file_pages: never wrong");
    else say("by remap_file_pages", judge(a, a + P, P, 1, 1));
    munmap(a, 2 * P); close(fd);

    // The same place once more, as an allocator that commits again does.
    fd = file(4);
    a = mmap(0, 2 * P, RW, MAP_SHARED, fd, 0);
    strcpy(a + P, "again");
    b = mmap(a, 2 * P, RW, MAP_SHARED | MAP_FIXED, fd, 0);
    printf("over itself: %d %s\n", a == b, b + P);
    printf("gone at once: %d\n", munmap(a, 2 * P));
    char old[8] = "";
    pread(fd, old, 5, P);
    printf("in the file: %s\n", old);
    close(fd);
    // the other kind first in the next round
  }
  pthread_t t[8];
  void *wrong = NULL, *one;
  for (int i = 0; i < 8; i++) pthread_create(t + i, 0, ring, 0);
  for (int i = 0; i < 8; i++) { pthread_join(t[i], &one); if (one) wrong = one; }
  printf("rings on eight threads: %s\n", wrong ? (char *)wrong : "never wrong");
  return 0;
}
