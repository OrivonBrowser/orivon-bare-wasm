// build: eh
// covers: f:mlock f:munlock f:mlock2 f:mlockall f:munlockall f:memfd_create f:remap_file_pages f:mincore
// The locking calls, mincore, membarrier, remap_file_pages and memfd_create.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>
#ifdef __wasm__
#include <sys/membarrier.h>
#else
int membarrier(int c, unsigned f) { return syscall(SYS_membarrier, c, f, 0); }
#endif
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <unistd.h>

#define OK(name, cond) printf("%s: %s\n", name, (cond) ? "yes" : "NO")
static const char *en(int e) { return e == 0 ? "0" : e == EINVAL ? "EINVAL" : e == ENOMEM ? "ENOMEM" : e == EPERM ? "EPERM" : e == EBADF ? "EBADF" : e == EFAULT ? "EFAULT" : e == ENOENT ? "ENOENT" : e == EEXIST ? "EEXIST" : "other"; }
#define CALL(name, x) do { errno = 0; int r_ = (x); printf("%s: %d %s\n", name, r_, r_ ? en(errno) : "-"); } while (0)

int main(void) {
  long P = sysconf(_SC_PAGESIZE);
  unsigned char *a = mmap(NULL, 4 * P, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  CALL("mlock", mlock(a, P));
  CALL("mlock unaligned", mlock(a + 1, 10));
  CALL("mlock len 0", mlock(a, 0));
  CALL("munlock", munlock(a, P));
  CALL("mlock2 0", mlock2(a, P, 0));
  CALL("mlock2 onfault", mlock2(a, P, MLOCK_ONFAULT));
  CALL("mlock2 bad flag", mlock2(a, P, 0x80));
  CALL("mlockall current", mlockall(MCL_CURRENT));
  CALL("mlockall future", mlockall(MCL_FUTURE));
  CALL("mlockall 0", mlockall(0));
  CALL("mlockall bad", mlockall(0x100));
  CALL("munlockall", munlockall());
  a[0] = 1; OK("memory unharmed", a[0] == 1);
  errno = 0; long r = membarrier(0 /* QUERY */, 0);
  OK("membarrier query answers", r >= 0 || errno == ENOSYS);
  errno = 0; r = membarrier(0x40000000, 0);
  OK("membarrier unknown command is EINVAL", r == -1 && (errno == EINVAL || errno == ENOSYS));
  unsigned char vec[8] = {0};
  CALL("mincore", mincore(a, 4 * P, vec));
  OK("touched page resident", vec[0] & 1);
  CALL("mincore unaligned", mincore(a + 1, P, vec));
  CALL("mincore len 0", mincore(a, 0, vec));
  munmap(a, 4 * P);
  CALL("mincore unmapped", mincore(a, P, vec));

  int fd = memfd_create("hello", MFD_CLOEXEC);
  OK("memfd_create", fd >= 0);
  struct stat st; fstat(fd, &st);
  OK("memfd empty regular", st.st_size == 0 && S_ISREG(st.st_mode));
  OK("memfd cloexec", fcntl(fd, F_GETFD) & FD_CLOEXEC);
  OK("memfd write", write(fd, "abcdef", 6) == 6);
  char buf[16] = {0};
  OK("memfd pread", pread(fd, buf, 16, 1) == 5 && !strcmp(buf, "bcdef"));
  CALL("memfd ftruncate", ftruncate(fd, 2 * P));
  unsigned char *m = mmap(NULL, 2 * P, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  OK("memfd map", m != MAP_FAILED && !memcmp(m, "abcdef", 6));
  m[P] = 'Z'; char z = 0;
  OK("memfd map store readable", pread(fd, &z, 1, P) == 1 && z == 'Z');
  int d = dup(fd); OK("memfd dup shares", pread(d, &z, 1, 0) == 1 && z == 'a');
  close(fd); close(d);
  OK("mapping outlives fd", m[P] == 'Z');
  munmap(m, 2 * P);
  fd = memfd_create("", 0);
  OK("memfd empty name", fd >= 0 && !(fcntl(fd, F_GETFD) & FD_CLOEXEC));
  close(fd);
  char longname[300]; memset(longname, 'n', 299); longname[299] = 0;
  errno = 0; OK("memfd long name", memfd_create(longname, 0) == -1 && errno == EINVAL);
  errno = 0; OK("memfd bad flag", memfd_create("x", 0x80000000u) == -1 && errno == EINVAL);
  fd = memfd_create("seal", MFD_ALLOW_SEALING);
  ftruncate(fd, P);
#ifdef F_ADD_SEALS
  CALL("add seal shrink", fcntl(fd, F_ADD_SEALS, F_SEAL_SHRINK));
  OK("get seals", fcntl(fd, F_GET_SEALS) == F_SEAL_SHRINK);
  errno = 0; OK("sealed shrink refused", ftruncate(fd, 0) == -1 && errno == EPERM);
  CALL("grow still fine", ftruncate(fd, 2 * P));
#endif
  close(fd);

  fd = open("rfp.tmp", O_RDWR | O_CREAT | O_TRUNC, 0600);
  for (int i = 0; i < 4; i++) { unsigned char pg = 'A' + i; pwrite(fd, &pg, 1, i * P); }
  ftruncate(fd, 4 * P);
  m = mmap(NULL, 4 * P, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  munmap(m + 3 * P, P); // its page is to be shown at another place: at two, where it is written, is refused here (twice.c)
  CALL("remap_file_pages", remap_file_pages(m, P, 0, 3, 0));
  OK("page 0 shows file page 3", m[0] == 'D' && m[P] == 'B');
  CALL("remap_file_pages private", remap_file_pages(a, P, 0, 0, 0));
  CALL("remap_file_pages prot", remap_file_pages(m, P, PROT_READ, 0, 0));
  munmap(m, 4 * P); close(fd); unlink("rfp.tmp");
  return 0;
}
