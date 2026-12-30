// build: eh
// env: ORIVON_MEMFD_OWN=1
// A memfd the program holds in its own memory (ORIVON_MEMFD_OWN): mapped, grown, moved, mapped twice, cut, read and written,
// each of which shows the same bytes. Built every way (TEST_BUILD), and compared with Linux.
// covers: f:ftruncate f:lseek f:mmap f:munmap f:pread f:pwrite f:remap_file_pages f:sysconf f:write
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define STEP (64 * 1024)

static void fail(const char *what) { perror(what); exit(1); }

static char *map(int fd, size_t length, long offset) {
  char *at = mmap(0, length, PROT_READ | PROT_WRITE, MAP_SHARED, fd, offset);
  if (at == MAP_FAILED) fail("mmap");
  return at;
}

static void file(const char *what, int fd, long offset) {
  char back[32] = "";
  if (pread(fd, back, 20, offset) < 0) fail("pread");
  printf("%s: %s\n", what, back);
}

int main(void) {
  // A shared mapping of another kind first: the program then has the memory it shares with other processes.
  if (mmap(0, STEP, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0) == MAP_FAILED) fail("shared");
  int fd = memfd_create("pool", MFD_CLOEXEC | MFD_ALLOW_SEALING);
  if (fd < 0 || ftruncate(fd, STEP)) fail("memfd");
  if (pwrite(fd, "before mapping", 14, 10) != 14) fail("pwrite");
  char *a = map(fd, STEP, 0);
  printf("mapped: %s\n", a + 10);
  // In a 32-bit program the shared memory is the top quarter of the addresses: the memfd is not there.
  printf("own: %s\n", sizeof(void *) == 8 || (uintptr_t)a < 0xc0000000u ? "yes" : "no");
  strcpy(a, "through memory");
  file("read", fd, 0);
  if (lseek(fd, 500, SEEK_SET) != 500 || write(fd, "written after", 13) != 13) fail("write");
  printf("after write: %s\n", a + 500);
  // Grown where it lies, then past something mapped behind it.
  if (ftruncate(fd, 2 * STEP)) fail("grow");
  a = mremap(a, STEP, 2 * STEP, MREMAP_MAYMOVE);
  if (a == MAP_FAILED) fail("mremap");
  strcpy(a + STEP, "second page");
  printf("grown: %s, %s\n", a, a + STEP);
  char *wall = mmap(0, STEP, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  if (ftruncate(fd, 8 * STEP)) fail("grow again");
  a = mremap(a, 2 * STEP, 8 * STEP, MREMAP_MAYMOVE);
  if (a == MAP_FAILED || wall == MAP_FAILED) fail("mremap moved");
  strcpy(a + 7 * STEP, "last page");
  printf("moved: %s, %s, %s\n", a, a + STEP, a + 7 * STEP);
  file("read of the last", fd, 7 * STEP);
  // A second mapping of a part.
  char *b = map(fd, STEP, STEP);
  strcpy(b, "by the second");
  printf("seen by the first: %s\n", a + STEP);
  strcpy(a + STEP, "by the first");
  printf("seen by the second: %s\n", b);
  if (munmap(b, STEP)) fail("munmap second");
  printf("first still: %s\n", a + STEP);
  // A part unmapped keeps what it held in the file.
  if (munmap(a + STEP, STEP)) fail("munmap part");
  file("unmapped part", fd, STEP);
  if (munmap(a, STEP) || munmap(a + 2 * STEP, 6 * STEP)) fail("munmap rest");
  file("unmapped start", fd, 0);
  file("unmapped last", fd, 7 * STEP);
  char *again = map(fd, 8 * STEP, 0);
  printf("mapped again: %s, %s, %s\n", again, again + STEP, again + 7 * STEP);
  // Another part of the file put at the first pages, which it moves to.
  if (munmap(again + STEP, STEP)) fail("munmap second part");
  if (remap_file_pages(again, STEP, 0, STEP / (size_t)sysconf(_SC_PAGESIZE), 0)) fail("remap_file_pages");
  printf("the second part at the first pages: %s\n", again);
  strcpy(again, "through them");
  file("read of the second part", fd, STEP);
  if (ftruncate(fd, 0) || ftruncate(fd, 8 * STEP)) fail("empty");
  printf("emptied: [%s%s]\n", again, again + 7 * STEP);
  // The descriptor closed, the memory stays.
  strcpy(again, "kept");
  close(fd);
  printf("closed: %s\n", again);
  if (munmap(again, 8 * STEP)) fail("munmap closed");
  return 0;
}
