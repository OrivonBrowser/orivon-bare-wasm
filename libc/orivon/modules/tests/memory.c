// mmap and what goes with it, as allocators use them: reserve, commit, give back, move, advise.
// covers: f:mmap f:posix_madvise
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define ANON (MAP_PRIVATE | MAP_ANONYMOUS)
static size_t P;

static const char *why(void) { return errno == ENOMEM ? "ENOMEM" : errno == EINVAL ? "EINVAL" : errno == EEXIST ? "EEXIST" : errno == EOPNOTSUPP ? "EOPNOTSUPP" : errno == EFAULT ? "EFAULT" : errno == EBADF ? "EBADF" : "other"; }
static void failed(const char *what, int bad) { printf("%s: %s\n", what, bad ? why() : "done"); }
static int zeros(const unsigned char *p, size_t n) { for (size_t i = 0; i < n; i++) if (p[i]) return 0; return 1; }

int main(void) {
  P = sysconf(_SC_PAGESIZE);
  // A reservation made usable piece by piece.
  unsigned char *big = mmap(0, 64 << 20, PROT_NONE, ANON | MAP_NORESERVE, -1, 0);
  printf("reserve: %d\n", big != MAP_FAILED);
  failed("commit part", mprotect(big, 4 * P, PROT_READ | PROT_WRITE));
  big[0] = 1; big[4 * P - 1] = 2;
  printf("commit by fixed: %d\n", mmap(big + 4 * P, 2 * P, PROT_READ | PROT_WRITE, ANON | MAP_FIXED, -1, 0) == big + 4 * P);
  memset(big + 4 * P, 7, 2 * P);
  failed("guard page", mprotect(big + 6 * P, P, PROT_NONE));
  failed("read only", mprotect(big, P, PROT_READ));
  failed("exec", mprotect(big + P, P, PROT_READ | PROT_EXEC));
  failed("mprotect inside a page", mprotect(big + 1, P, PROT_READ) != 0);
  failed("mprotect of a bad protection", mprotect(big, P, 0x100) != 0);
  failed("madvise dontneed", madvise(big + 4 * P, 2 * P, MADV_DONTNEED));
  printf("dontneed zeroes: %d, the rest stays: %d\n", zeros(big + 4 * P, 2 * P), big[4 * P - 1]);
  failed("madvise free", madvise(big + 4 * P, P, MADV_FREE));
  failed("madvise of no advice", madvise(big, P, 999) != 0);
  failed("madvise inside a page", madvise(big + 7, P, MADV_NORMAL) != 0);
  printf("posix_madvise: %d %d, bad %d\n", posix_madvise(big, P, POSIX_MADV_DONTNEED), posix_madvise(big, P, POSIX_MADV_WILLNEED), posix_madvise(big, P, 99) == EINVAL);
  printf("dontneed by posix_madvise keeps: %d\n", big[0]);
  unsigned char vector[4] = { 0 };
  failed("mincore", mincore(big, 2 * P, vector));
  failed("mlock", mlock(big, P));
  failed("mlock2 onfault", mlock2(big, P, MLOCK_ONFAULT));
  failed("mlock2 of bad flags", mlock2(big, P, 64) != 0);
  failed("munlock", munlock(big, P));
  failed("mlockall of nothing", mlockall(0) != 0);
  failed("munlockall", munlockall());
  failed("unmap a middle part", munmap(big + 2 * P, P));
  printf("around the hole: %d %d\n", big[0], big[4 * P - 1]);
  failed("madvise over the hole", madvise(big + P, 2 * P, MADV_NORMAL) != 0);
  failed("mlock over the hole", mlock(big + P, 2 * P) != 0);
  unsigned char *again = mmap(big + 2 * P, P, PROT_READ | PROT_WRITE, ANON | MAP_FIXED_NOREPLACE, -1, 0);
  printf("noreplace into the hole: %d, fresh %d\n", again == big + 2 * P, zeros(big + 2 * P, P));
  failed("noreplace over a mapping", mmap(big, P, PROT_READ, ANON | MAP_FIXED_NOREPLACE, -1, 0) == MAP_FAILED);
  printf("a hint over a mapping is passed over: %d\n", mmap(big, P, PROT_READ, ANON, -1, 0) != big);
  failed("unmap all", munmap(big, 64 << 20));

  // Flags.
  int flags_fd = open("v", O_CREAT | O_RDWR | O_TRUNC, 0644);
  write(flags_fd, "v", 1);
  unsigned char *p = mmap(0, P, PROT_READ, MAP_SHARED_VALIDATE, flags_fd, 0);
  printf("shared validate: %d\n", p != MAP_FAILED && p[0] == 'v');
  failed("shared validate of an unknown flag", mmap(0, P, PROT_READ, MAP_SHARED_VALIDATE | 0x400000, flags_fd, 0) == MAP_FAILED);
  failed("shared validate without a file", mmap(0, P, PROT_READ, MAP_SHARED_VALIDATE | MAP_ANONYMOUS, -1, 0) == MAP_FAILED);
  printf("growsdown: %d\n", mmap(0, P, PROT_READ | PROT_WRITE, ANON | MAP_GROWSDOWN | MAP_STACK, -1, 0) != MAP_FAILED);
  p = mmap(0, P, PROT_READ | PROT_WRITE, ANON | MAP_32BIT, -1, 0);
  printf("32bit: %d\n", p != MAP_FAILED && (uintptr_t)p < 0x80000000u);
  failed("huge pages", mmap(0, 32 << 20, PROT_READ, ANON | MAP_HUGETLB | (30 << MAP_HUGE_SHIFT), -1, 0) == MAP_FAILED);
  failed("no type", mmap(0, P, PROT_READ, MAP_ANONYMOUS, -1, 0) == MAP_FAILED);
  failed("fixed inside a page", mmap((void *)(P * 100 + 1), P, PROT_READ, ANON | MAP_FIXED, -1, 0) == MAP_FAILED);
  failed("more than there is", mmap(0, (size_t)-1 - 4 * P, PROT_READ | PROT_WRITE, ANON, -1, 0) == MAP_FAILED);
  printf("populate and locked: %d\n", mmap(0, P, PROT_READ, ANON | MAP_POPULATE | MAP_LOCKED | MAP_NONBLOCK, -1, 0) != MAP_FAILED);

  // mremap: growing and moving keep what was there.
  unsigned char *m = mmap(0, 2 * P, PROT_READ | PROT_WRITE, ANON, -1, 0);
  unsigned char *wall = mmap(0, P, PROT_READ | PROT_WRITE, ANON, -1, 0);
  memset(m, 5, 2 * P);
  unsigned char *moved = mremap(m, 2 * P, 64 * P, MREMAP_MAYMOVE);
  printf("grow and move: %d, kept %d %d, new zero %d\n", moved != MAP_FAILED, moved[0], moved[2 * P - 1], zeros(moved + 2 * P, 62 * P));
  unsigned char *shrunk = mremap(moved, 64 * P, P, 0);
  printf("shrink in place: %d\n", shrunk == moved);
  unsigned char *target = mmap(0, 4 * P, PROT_NONE, ANON, -1, 0);
  unsigned char *fixed = mremap(shrunk, P, 2 * P, MREMAP_MAYMOVE | MREMAP_FIXED, target);
  printf("to a fixed place: %d, kept %d\n", fixed == target, fixed[P - 1]);
  failed("fixed without maymove", mremap(fixed, 2 * P, P, MREMAP_FIXED, m) == MAP_FAILED);
  failed("mremap of nothing mapped", mremap(wall + (1 << 30), P, 2 * P, MREMAP_MAYMOVE) == MAP_FAILED);

  // Wiped in a child, kept in the parent.
  unsigned char *secret = mmap(0, P, PROT_READ | PROT_WRITE, ANON, -1, 0);
  secret[0] = 9;
  failed("wipe on fork", madvise(secret, P, MADV_WIPEONFORK));
  printf("the parent keeps it: %d\n", secret[0]);

  return 0;
}
