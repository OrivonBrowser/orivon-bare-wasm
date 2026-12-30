// The room a file system reports, the calls that flush it, and the kinds of file that are not regular.
// build: fork
// covers: f:statvfs f:fstatvfs f:statfs f:fstatfs f:mkfifo f:mkfifoat f:mknod f:mknodat
#include "t.h"
#include <sys/statvfs.h>
#include <sys/vfs.h>
#include <sys/sysmacros.h>
#include <sys/wait.h>

static const char *kind(const char *p) {
  struct stat s;
  if (lstat(p, &s)) return "gone";
  return S_ISFIFO(s.st_mode) ? "fifo" : S_ISREG(s.st_mode) ? "file" : S_ISSOCK(s.st_mode) ? "sock" : S_ISCHR(s.st_mode) ? "chr" : "other";
}

int main(void) {
  struct statvfs v, w;
  struct statfs f, g;
  put("f", "x");
  int fd = open("f", O_RDONLY);
  CK("statvfs", statvfs(".", &v));
  printf("  bsize %d frsize %d blocks %d free<=blocks %d avail<=free %d namemax %lu\n", v.f_bsize > 0, v.f_frsize > 0, v.f_blocks > 0, v.f_bfree <= v.f_blocks, v.f_bavail <= v.f_bfree, v.f_namemax);
  CK("fstatvfs", fstatvfs(fd, &w));
  printf("  same %d %d\n", w.f_bsize == v.f_bsize, w.f_namemax == v.f_namemax);
  CK("statvfs file", statvfs("f", &w));
  CK("statvfs missing", statvfs("none", &w));
  CK("fstatvfs bad", fstatvfs(99, &w));
  CK("statfs", statfs(".", &f));
  printf("  bsize %d blocks %d free<=blocks %d namelen %ld type %d\n", f.f_bsize > 0, f.f_blocks > 0, f.f_bfree <= f.f_blocks, (long)f.f_namelen, f.f_type != 0);
  CK("fstatfs", fstatfs(fd, &g));
  printf("  same %d\n", f.f_type == g.f_type);
  CK("statfs missing", statfs("none", &g));
  CK("fstatfs bad", fstatfs(99, &g));
  // Named pipes.
  CK("mkfifo", mkfifo("p", 0600)); printf("  %s\n", kind("p"));
  CK("mkfifo again", mkfifo("p", 0600));
  CK("mkfifo over file", mkfifo("f", 0600));
  CK("mkfifo missing folder", mkfifo("no/p", 0600));
  mkdir("d", 0755);
  int d = open("d", O_RDONLY);
  CK("mkfifoat", mkfifoat(d, "q", 0600)); printf("  %s\n", kind("d/q"));
  CK("mkfifoat bad", mkfifoat(99, "q", 0600));
  CK("mknod fifo", mknod("n", S_IFIFO | 0600, 0)); printf("  %s\n", kind("n"));
  CK("mknod regular", mknod("r", S_IFREG | 0600, 0)); printf("  %s\n", kind("r"));
  CK("mknod no type", mknod("r2", 0600, 0)); printf("  %s\n", kind("r2"));
  CK("mknod again", mknod("r", S_IFREG | 0600, 0));
  CK("mknod dir", mknod("x", S_IFDIR | 0755, 0));
  CK("mknod chr", mknod("c", S_IFCHR | 0600, makedev(1, 3)));
  CK("mknod blk", mknod("b", S_IFBLK | 0600, makedev(8, 0)));
  CK("mknodat fifo", mknodat(d, "m", S_IFIFO | 0600, 0)); printf("  %s\n", kind("d/m"));
  CK("mknodat bad", mknodat(99, "m2", S_IFIFO | 0600, 0));
  // A pipe passes data between two ends, among a program and its child.
  fflush(stdout);
  pid_t pid = fork();
  if (pid == 0) {
    int o = open("p", O_WRONLY);
    write(o, "through", 7);
    _exit(0);
  }
  int in = open("p", O_RDONLY);
  char b[16] = {0};
  CK("read the pipe", read(in, b, 7)); printf("  %s\n", b);
  CK("then the end", read(in, b, 7));
  waitpid(pid, 0, 0);
  CK("seek a pipe", lseek(in, 0, SEEK_SET));
  struct stat s; fstat(in, &s); printf("  fifo %d\n", S_ISFIFO(s.st_mode));
  close(in);
  CKFD("nonblock read end opens alone", in, open("p", O_RDONLY | O_NONBLOCK));
  close(in);
  CKFD("nonblock write end with no reader", in, open("p", O_WRONLY | O_NONBLOCK));
  CKFD("O_RDWR on a pipe", in, open("p", O_RDWR));
  CK("write and read", (write(in, "z", 1), read(in, b, 5)));
  close(in);
  CK("unlink pipe", unlink("p"));
  CK("rename pipe", rename("n", "n2")); printf("  %s\n", kind("n2"));
  return 0;
}
