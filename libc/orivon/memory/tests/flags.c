// build: eh
// covers: o:MAP_ANON o:MAP_DENYWRITE o:MAP_EXECUTABLE o:MAP_LOCKED o:MAP_NONBLOCK o:MAP_NORESERVE o:MAP_POPULATE o:MAP_STACK o:MAP_32BIT o:MAP_GROWSDOWN o:MAP_SHARED_VALIDATE o:56 o:58 o:PROT_EXEC o:PROT_NONE
// Every mmap flag and protection the table names: accepted, and what the program then sees.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define OK(name, cond) printf("%s: %s\n", name, (cond) ? "yes" : "NO")

static void anon(const char *name, int extra, long P) {
  errno = 0;
  unsigned char *a = mmap(NULL, 2 * P, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | extra, -1, 0);
  int good = a != MAP_FAILED;
  if (good) { good = !a[0] && !a[2 * P - 1]; a[0] = 1; a[2 * P - 1] = 2; good = good && a[0] == 1 && a[2 * P - 1] == 2; good = good && !munmap(a, 2 * P); }
  OK(name, good);
}

int main(void) {
  long P = sysconf(_SC_PAGESIZE);
  anon("MAP_ANON", MAP_ANON, P);
  anon("MAP_DENYWRITE", MAP_DENYWRITE, P);
  anon("MAP_EXECUTABLE", MAP_EXECUTABLE, P);
  anon("MAP_LOCKED", MAP_LOCKED, P);
  anon("MAP_NONBLOCK", MAP_NONBLOCK, P);
  anon("MAP_NORESERVE", MAP_NORESERVE, P);
  anon("MAP_POPULATE", MAP_POPULATE, P);
  anon("MAP_STACK", MAP_STACK, P);
  anon("MAP_POPULATE|MAP_NONBLOCK", MAP_POPULATE | MAP_NONBLOCK, P);
#ifdef MAP_GROWSDOWN
  anon("MAP_GROWSDOWN", MAP_GROWSDOWN, P);
#endif
#ifdef MAP_32BIT
  anon("MAP_32BIT", MAP_32BIT, P);
#endif
  int fd = open("flags.tmp", O_RDWR | O_CREAT | O_TRUNC, 0600);
  ftruncate(fd, 2 * P);
  unsigned char *v = mmap(NULL, P, PROT_READ | PROT_WRITE, MAP_SHARED_VALIDATE, fd, 0);
  OK("MAP_SHARED_VALIDATE maps", v != MAP_FAILED);
  if (v != MAP_FAILED) { v[1] = 'v'; char c = 0; msync(v, P, MS_SYNC); OK("MAP_SHARED_VALIDATE shares", pread(fd, &c, 1, 1) == 1 && c == 'v'); munmap(v, P); }
  errno = 0;
  void *bad = mmap(NULL, P, PROT_READ, MAP_SHARED_VALIDATE | 0x200000, fd, 0);
  OK("MAP_SHARED_VALIDATE refuses an unknown flag", bad == MAP_FAILED && errno == EOPNOTSUPP);
  unsigned char *s = mmap(NULL, 2 * P, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
  unsigned char *t = mmap(NULL, 2 * P, PROT_READ, MAP_SHARED, fd, 0);
  OK("MAP_SHARED", s != MAP_FAILED && t != MAP_FAILED);
  char c = 0;
  s[10] = 'b';
  OK("read sees store before msync", pread(fd, &c, 1, 10) == 1 && c == 'b');
  OK("other view sees store", t[10] == 'b');
  pwrite(fd, "w", 1, P + 11);
  OK("views see write()", s[P + 11] == 'w' && t[P + 11] == 'w');
  msync(s, 2 * P, MS_SYNC);
  OK("read sees store after msync", pread(fd, &c, 1, 10) == 1 && c == 'b');
  lseek(fd, 20, SEEK_SET); write(fd, "seek", 4);
  OK("view sees write at offset", !memcmp(s + 20, "seek", 4));
  unsigned char *q = mmap(NULL, P, PROT_READ | PROT_WRITE, MAP_PRIVATE, fd, 0);
  OK("MAP_PRIVATE", q != MAP_FAILED && q[10] == 'b');
  if (q != MAP_FAILED) { q[10] = 'q'; OK("private store not shared", s[10] == 'b' && pread(fd, &c, 1, 10) == 1 && c == 'b'); munmap(q, P); }
  unsigned char *x = mmap(NULL, P, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  OK("PROT_NONE accepted", x != MAP_FAILED);
  OK("then readable after mprotect", !mprotect(x, P, PROT_READ | PROT_WRITE) && (x[0] = 3) == 3);
  munmap(x, P);
  x = mmap(NULL, P, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  OK("PROT_EXEC accepted", x != MAP_FAILED);
  if (x != MAP_FAILED) { x[0] = 4; OK("exec page holds data", x[0] == 4); munmap(x, P); }
  unlink("flags.tmp");
  return 0;
}
