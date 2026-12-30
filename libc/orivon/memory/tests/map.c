// build: eh
// covers: f:mmap f:munmap f:msync f:mprotect f:madvise f:posix_madvise f:mincore o:MAP_ANONYMOUS o:MAP_PRIVATE o:MAP_SHARED o:57
// mmap, munmap, mprotect, msync, madvise: what a program sees, from the manual pages.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

static const char *en(int e) {
  switch (e) {
  case 0: return "0"; case EINVAL: return "EINVAL"; case EBADF: return "EBADF"; case EACCES: return "EACCES";
  case ENODEV: return "ENODEV"; case ENOMEM: return "ENOMEM"; case EEXIST: return "EEXIST"; case ENXIO: return "ENXIO";
  case EPERM: return "EPERM"; case EAGAIN: return "EAGAIN"; case EFAULT: return "EFAULT"; case EOVERFLOW: return "EOVERFLOW";
  default: { static char b[16]; snprintf(b, sizeof b, "errno%d", e); return b; } }
}
#define OK(name, cond) printf("%s: %s\n", name, (cond) ? "yes" : "NO")
#define MAPERR(name, ...) do { errno = 0; void *m_ = mmap(__VA_ARGS__); printf("%s: %s\n", name, m_ == MAP_FAILED ? en(errno) : "mapped"); if (m_ != MAP_FAILED) munmap(m_, P); } while (0)
#define CALL(name, x) do { errno = 0; int r_ = (x); printf("%s: %d %s\n", name, r_, r_ ? en(errno) : "-"); } while (0)

static int allzero(const unsigned char *p, size_t n) { for (size_t i = 0; i < n; i++) if (p[i]) return 0; return 1; }

int main(void) {
  long P = sysconf(_SC_PAGESIZE);
  OK("pagesize matches getpagesize", P == getpagesize() && P >= 4096 && (P & (P - 1)) == 0);
  unsigned char *a = mmap(NULL, 4 * P, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  OK("anon map", a != MAP_FAILED);
  OK("anon aligned", ((uintptr_t)a % P) == 0);
  OK("anon zero", allzero(a, 4 * P));
  memset(a, 0x5a, 4 * P);
  CALL("unmap anon", munmap(a, 4 * P));
  a = mmap(NULL, 4 * P, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  OK("zero again after unmap", a != MAP_FAILED && allzero(a, 4 * P));
  munmap(a, 4 * P);
  unsigned char *one = mmap(NULL, 1, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  OK("len 1", one != MAP_FAILED);
  OK("len 1 whole page usable", (one[P - 1] = 7) == 7);
  CALL("unmap len 1", munmap(one, 1));
  MAPERR("len 0", NULL, 0, PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  MAPERR("no sharing type", NULL, P, PROT_READ, MAP_ANONYMOUS, -1, 0);
  MAPERR("len huge", NULL, (size_t)-1, PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  MAPERR("bad fd", NULL, P, PROT_READ, MAP_PRIVATE, 999, 0);
  MAPERR("fd -1 no anon", NULL, P, PROT_READ, MAP_PRIVATE, -1, 0);

  char name[] = "map.tmp";
  int fd = open(name, O_RDWR | O_CREAT | O_TRUNC, 0600);
  OK("file open", fd >= 0);
  unsigned char *pat = malloc(3 * P + 100);
  for (long i = 0; i < 3 * P + 100; i++) pat[i] = (unsigned char)(i * 7 + i / 251);
  OK("write file", write(fd, pat, 3 * P + 100) == 3 * P + 100);
  unsigned char *f = mmap(NULL, 3 * P + 100, PROT_READ, MAP_PRIVATE, fd, 0);
  OK("file private map", f != MAP_FAILED);
  OK("file contents", !memcmp(f, pat, 3 * P + 100));
  OK("tail of last page zero", allzero(f + 3 * P + 100, P - 100));
  OK("offset unchanged by mmap", lseek(fd, 0, SEEK_CUR) == 3 * P + 100);
  munmap(f, 3 * P + 100);
  f = mmap(NULL, P, PROT_READ, MAP_PRIVATE, fd, 2 * P);
  OK("offset map", f != MAP_FAILED && !memcmp(f, pat + 2 * P, P));
  munmap(f, P);
  MAPERR("offset unaligned", NULL, P, PROT_READ, MAP_PRIVATE, fd, 1);
  errno = 0; OK("offset negative refused", mmap(NULL, P, PROT_READ, MAP_PRIVATE, fd, -P) == MAP_FAILED && (errno == EINVAL || errno == EOVERFLOW));

  int ro = open(name, O_RDONLY), wo = open(name, O_WRONLY);
  MAPERR("shared write on rdonly", NULL, P, PROT_READ | PROT_WRITE, MAP_SHARED, ro, 0);
  MAPERR("private on wronly", NULL, P, PROT_READ, MAP_PRIVATE, wo, 0);
  unsigned char *pr = mmap(NULL, P, PROT_READ | PROT_WRITE, MAP_PRIVATE, ro, 0);
  OK("private write on rdonly", pr != MAP_FAILED);
  if (pr != MAP_FAILED) { pr[0] ^= 0xff; unsigned char c; OK("private change not in file", pread(fd, &c, 1, 0) == 1 && c == pat[0]); munmap(pr, P); }
  close(ro); close(wo);

  int d = open(".", O_RDONLY);
  MAPERR("directory", NULL, P, PROT_READ, MAP_PRIVATE, d, 0);
  close(d);
  int pp[2]; pipe(pp);
  MAPERR("pipe", NULL, P, PROT_READ, MAP_PRIVATE, pp[0], 0);
  int sv[2]; socketpair(AF_UNIX, SOCK_STREAM, 0, sv);
  MAPERR("socket", NULL, P, PROT_READ, MAP_PRIVATE, sv[0], 0);

  unsigned char *s = mmap(NULL, 3 * P + 100, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  OK("shared map", s != MAP_FAILED);
  memcpy(s + 10, "shared-write", 12);
  CALL("msync sync", msync(s, 3 * P + 100, MS_SYNC));
  char buf[64];
  OK("shared write in file", pread(fd, buf, 12, 10) == 12 && !memcmp(buf, "shared-write", 12));
  OK("pwrite seen in map", pwrite(fd, "PWRITE", 6, P + 5) == 6 && !memcmp(s + P + 5, "PWRITE", 6));
  CALL("msync async", msync(s, P, MS_ASYNC));
  CALL("msync invalidate", msync(s, P, MS_SYNC | MS_INVALIDATE));
  CALL("msync sync+async", msync(s, P, MS_SYNC | MS_ASYNC));
  CALL("msync bad flag", msync(s, P, 64));
  CALL("msync unaligned", msync(s + 1, P, MS_SYNC));
  close(fd);
  s[20] = 'Z';
  CALL("msync after close", msync(s, P, MS_SYNC));
  fd = open(name, O_RDWR);
  OK("write after close reaches file", pread(fd, buf, 1, 20) == 1 && buf[0] == 'Z');
  s[30] = 'Q';
  CALL("unmap shared", munmap(s, 3 * P + 100));
  OK("unmap flushes", pread(fd, buf, 1, 30) == 1 && buf[0] == 'Q');
  struct stat st; fstat(fd, &st);
  OK("mapping never grows file", st.st_size == 3 * P + 100);

  // Two mappings of one file in one process.
  unsigned char *m1 = mmap(NULL, P, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  unsigned char *m2 = mmap(NULL, P, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  OK("two maps", m1 != MAP_FAILED && m2 != MAP_FAILED);
  m1[100] = 'A'; msync(m1, P, MS_SYNC);
  OK("second map sees first", m2[100] == 'A');
  OK("read sees map", pread(fd, buf, 1, 100) == 1 && buf[0] == 'A');
  munmap(m1, P); munmap(m2, P);

  // Partial unmap in the middle.
  a = mmap(NULL, 6 * P, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  for (int i = 0; i < 6; i++) a[i * P] = 10 + i;
  CALL("unmap middle", munmap(a + 2 * P, 2 * P));
  OK("ends kept", a[0] == 10 && a[P] == 11 && a[4 * P] == 14 && a[5 * P] == 15);
  unsigned char *back = mmap(a + 2 * P, 2 * P, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
  OK("fixed into hole", back == a + 2 * P && allzero(back, 2 * P));
  unsigned char *over = mmap(a + P, P, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
  OK("fixed over replaces with zero", over == a + P && a[P] == 0 && a[0] == 10 && a[4 * P] == 14);
  over = mmap(a + 4 * P, P, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_FIXED, fd, 0);
  OK("fixed file over anon", over == a + 4 * P && a[4 * P + 100] == 'A' && a[5 * P] == 15);
  MAPERR("fixed unaligned", a + 1, P, PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
#ifdef MAP_FIXED_NOREPLACE
  MAPERR("fixed noreplace taken", a, P, PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
#endif
  CALL("unmap all", munmap(a, 6 * P));
  CALL("unmap twice", munmap(a, 6 * P));
  CALL("unmap unaligned", munmap(a + 1, P));
  CALL("unmap len 0", munmap(a, 0));

  a = mmap(NULL, 2 * P, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  a[0] = 3;
  CALL("mprotect read", mprotect(a, P, PROT_READ));
  OK("still readable", a[0] == 3);
  CALL("mprotect rw", mprotect(a, P, PROT_READ | PROT_WRITE));
  a[0] = 4; OK("writable again", a[0] == 4);
  CALL("mprotect len 0", mprotect(a, 0, PROT_READ));
  CALL("mprotect unaligned", mprotect(a + 1, P, PROT_READ));
  CALL("mprotect bad prot", mprotect(a, P, 0x100000));
  CALL("madvise dontneed", madvise(a, P, MADV_DONTNEED));
  OK("dontneed zeroes private anon", a[0] == 0);
  CALL("madvise normal", madvise(a, P, MADV_NORMAL));
  CALL("madvise willneed", madvise(a, P, MADV_WILLNEED));
  CALL("madvise sequential", madvise(a, P, MADV_SEQUENTIAL));
  CALL("madvise random", madvise(a, P, MADV_RANDOM));
  CALL("madvise bad advice", madvise(a, P, 12345));
  CALL("madvise unaligned", madvise(a + 1, P, MADV_NORMAL));
  errno = 0; int r = posix_madvise(a, P, POSIX_MADV_SEQUENTIAL);
  printf("posix_madvise: %d\n", r);
  r = posix_madvise(a, P, 999);
  printf("posix_madvise bad: %s\n", en(r));
  a[0] = 9; r = posix_madvise(a, P, POSIX_MADV_DONTNEED);
  printf("posix_madvise dontneed keeps: %d %d\n", r, a[0]);
  CALL("mlock", mlock(a, P));
  CALL("munlock", munlock(a, P));
  unsigned char vec[4] = {9, 9, 9, 9};
  errno = 0; r = mincore(a, 2 * P, vec);
  printf("mincore: %d %s first %d\n", r, r ? en(errno) : "-", vec[0] & 1);
  munmap(a, 2 * P);
  unlink(name);
  return 0;
}
