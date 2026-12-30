// covers: f:fsync f:fdatasync f:sync f:syncfs f:sync_file_range f:posix_fadvise f:posix_fallocate f:ftruncate o:O_DSYNC o:O_SYNC f:rename f:linkat f:fallocate
// build: fork
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#define N(x) if (e == x) return #x;
static const char *name (int e) { N(EBADF) N(EINVAL) N(ESPIPE) N(ENOMEM) N(EEXIST) N(EPERM) N(EACCES) N(EISDIR) N(ENOENT) return e ? "other" : "0"; }
static void see (const char *what, long r) { printf("%s: %ld %s\n", what, r, name(r < 0 ? errno : 0)); }
static void err (const char *what, int r) { printf("%s: %s\n", what, name(r)); }
static long size_of (const char *p) { struct stat s; return stat(p, &s) ? -1 : (long)s.st_size; }
int main (void) {
  setvbuf(stdout, 0, _IOLBF, 0); char b[64] = {0};
  mkdir("d", 0700); int fd = open("d/a", O_CREAT | O_RDWR, 0600); see("write", write(fd, "hello", 5));
  see("fsync", fsync(fd)); see("fdatasync", fdatasync(fd));
  int dfd = open("d", O_RDONLY | O_DIRECTORY); see("dir open", dfd < 0 ? -1 : 0); see("dir fsync", fsync(dfd)); see("dir fdatasync", fdatasync(dfd));
  int rfd = open("d/a", O_RDONLY); see("fsync read-only", fsync(rfd));
  errno = 0; sync(); see("syncfs", syncfs(fd));
  see("syncfs bad", syncfs(999)); see("fsync bad", fsync(999));
  int pp[2]; pipe(pp); see("fsync pipe", fsync(pp[1])); see("fdatasync pipe", fdatasync(pp[0]));
  see("sync_file_range", sync_file_range(fd, 0, 0, SYNC_FILE_RANGE_WRITE));
  see("sync_file_range bad flags", sync_file_range(fd, 0, 0, 64)); see("sync_file_range neg", sync_file_range(fd, -1, 0, SYNC_FILE_RANGE_WRITE)); see("sync_file_range pipe", sync_file_range(pp[1], 0, 0, SYNC_FILE_RANGE_WRITE));
  err("fadvise", posix_fadvise(fd, 0, 0, POSIX_FADV_DONTNEED)); err("fadvise bad", posix_fadvise(fd, 0, 0, 99)); err("fadvise pipe", posix_fadvise(pp[0], 0, 0, POSIX_FADV_NORMAL));
  err("fallocate grow", posix_fallocate(fd, 0, 100)); see("size", size_of("d/a")); err("fallocate inside", posix_fallocate(fd, 0, 10)); see("size kept", size_of("d/a"));
  err("fallocate len0", posix_fallocate(fd, 0, 0)); err("fallocate neg", posix_fallocate(fd, -1, 5)); err("fallocate ro", posix_fallocate(rfd, 0, 200)); err("fallocate pipe", posix_fallocate(pp[1], 0, 5)); err("fallocate bad", posix_fallocate(999, 0, 5));
  see("pread after", pread(fd, b, 8, 0)); printf("bytes %.5s %d %d\n", b, b[5], b[7]);
  see("ftruncate shrink", ftruncate(fd, 3)); see("size", size_of("d/a")); see("ftruncate grow", ftruncate(fd, 4096)); see("pread zeros", pread(fd, b, 6, 0)); printf("bytes %.3s %d %d\n", b, b[3], b[5]);
  see("ftruncate neg", ftruncate(fd, -1)); see("ftruncate ro", ftruncate(rfd, 1)); see("ftruncate pipe", ftruncate(pp[1], 1));
  int s = open("d/s", O_CREAT | O_WRONLY | O_SYNC, 0600), ds = open("d/ds", O_CREAT | O_WRONLY | O_DSYNC, 0600);
  see("O_SYNC write", write(s, "x", 1)); see("O_DSYNC write", write(ds, "y", 1)); printf("flags %d %d\n", (fcntl(s, F_GETFL) & O_SYNC) == O_SYNC, (fcntl(ds, F_GETFL) & O_DSYNC) == O_DSYNC);
  /* rename over an open file: the old descriptor keeps the old bytes */
  int n = open("d/new", O_CREAT | O_WRONLY, 0600); write(n, "NEW", 3); fsync(n); close(n);
  see("rename over open", rename("d/new", "d/a")); see("dir fsync after", fsync(dfd));
  see("old pread", pread(fd, b, 3, 0)); printf("old %.3s size now %ld\n", b, size_of("d/a")); see("write old", pwrite(fd, "OLD", 3, 0)); printf("name size %ld\n", size_of("d/a"));
  struct stat st; see("fstat old", fstat(fd, &st)); printf("old nlink %d size %ld\n", (int)st.st_nlink, (long)st.st_size);
  see("link", link("d/a", "d/b")); see("link again", link("d/a", "d/b")); unlink("d/b");
  /* after fork the two share the descriptor's offset, and what one syncs the other reads */
  int w = open("d/w", O_CREAT | O_RDWR | O_APPEND, 0600);
  if (!fork()) { for (int i = 0; i < 200; i++) write(w, "c", 1); fsync(w); _exit(0); }
  for (int i = 0; i < 200; i++) write(w, "p", 1); wait(0); see("append both", size_of("d/w"));
  int np = 0, nc = 0; char all[500]; int got = pread(w, all, sizeof all, 0); for (int i = 0; i < got; i++) { np += all[i] == 'p'; nc += all[i] == 'c'; } printf("p %d c %d\n", np, nc);
  /* a write through a map is read back by read, after msync and without it */
  int m = open("d/m", O_CREAT | O_RDWR | O_TRUNC, 0600); ftruncate(m, 8192); char *p = mmap(0, 8192, PROT_READ | PROT_WRITE, MAP_SHARED, m, 0); see("mmap", p == MAP_FAILED ? -1 : 0);
  memcpy(p + 100, "mapped", 6); see("pread before msync", pread(m, b, 6, 100)); printf("%.6s\n", b); see("msync", msync(p, 8192, MS_SYNC));
  pwrite(m, "called", 6, 4100); printf("map sees %.6s\n", p + 4100);
  see("msync bad align", msync(p + 1, 10, MS_SYNC)); see("msync both", msync(p, 10, MS_SYNC | MS_ASYNC)); see("msync unmapped", msync((void *)0x40000000, 4096, MS_SYNC));
  see("munmap", munmap(p, 8192));
  unlink("d/a"); unlink("d/s"); unlink("d/ds"); unlink("d/w"); unlink("d/m"); see("rmdir", rmdir("d"));
  return 0;
}
