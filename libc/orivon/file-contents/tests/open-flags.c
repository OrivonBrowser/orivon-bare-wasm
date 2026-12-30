// open's flags, openat, creat, close and posix_close.
// covers: f:open f:openat f:creat f:close f:posix_close o:O_APPEND o:O_CLOEXEC o:O_CREAT o:O_DSYNC o:O_EXCL o:O_NOCTTY o:O_NOFOLLOW o:O_NONBLOCK o:O_RDONLY o:O_RDWR o:O_RSYNC o:O_SYNC o:O_TRUNC o:O_WRONLY o:O_PATH o:O_NDELAY o:O_DIRECT o:O_LARGEFILE o:O_NOATIME
#include "t.h"
#include <sys/wait.h>
#ifdef __GLIBC__ // glibc has no posix_close yet; with flags 0 it is close
#define posix_close(fd, flag) close(fd)
#endif

static void flags(const char *what, int fd) {
  int f = fcntl(fd, F_GETFL), d = fcntl(fd, F_GETFD);
  printf("%s: acc %d%s%s%s cloexec %d\n", what, f & O_ACCMODE, f & O_APPEND ? " append" : "", f & O_NONBLOCK ? " nonblock" : "",
         (f & O_SYNC) == O_SYNC ? " sync" : (f & O_DSYNC) ? " dsync" : "", d & FD_CLOEXEC);
}

int main(int argc, char **argv) {
  if (argc > 1 && !strcmp(argv[1], "after")) {
    CK("after exec, the cloexec one", fcntl(atoi(argv[2]), F_GETFD));
    CK("after exec, the other", fcntl(atoi(argv[3]), F_GETFD));
    return 0;
  }
  int fd, fd2;
  char b[64];
  CKFD("creat a new file", fd, open("a", O_WRONLY | O_CREAT, 0644));
  flags("O_WRONLY", fd);
  CK("write", write(fd, "hello", 5));
  CK("read from write only", read(fd, b, 1));
  CK("close", close(fd));
  CK("close again", close(fd));
  CK("close -1", close(-1));
  CKFD("O_RDONLY", fd, open("a", O_RDONLY));
  flags("O_RDONLY", fd);
  CK("write to read only", write(fd, "x", 1));
  CK("ftruncate read only", ftruncate(fd, 0));
  CK("read", read(fd, b, sizeof b));
  CK("read at the end", read(fd, b, sizeof b));
  close(fd);
  CKFD("O_RDWR", fd, open("a", O_RDWR));
  flags("O_RDWR", fd);
  CK("read 2", read(fd, b, 2));
  CK("write after read", write(fd, "LL", 2));
  close(fd);
  printf("a is %s\n", slurp("a"));
  CKFD("O_CREAT on an existing one keeps it", fd, open("a", O_RDONLY | O_CREAT, 0600));
  printf("size %lld\n", size_of("a"));
  close(fd);
  CKFD("O_EXCL existing", fd, open("a", O_WRONLY | O_CREAT | O_EXCL, 0644));
  CKFD("O_EXCL new", fd, open("e", O_WRONLY | O_CREAT | O_EXCL, 0644));
  close(fd);
  symlink("a", "ln");
  symlink("nowhere", "dangling");
  CKFD("O_EXCL on a link to a file", fd, open("ln", O_WRONLY | O_CREAT | O_EXCL, 0644));
  CKFD("O_EXCL on a dangling link", fd, open("dangling", O_WRONLY | O_CREAT | O_EXCL, 0644));
  CK("its target was not made", size_of("nowhere"));
  CKFD("O_CREAT through a dangling link", fd, open("dangling", O_WRONLY | O_CREAT, 0644));
  CK("its target was made", size_of("nowhere"));
  close(fd);
  CKFD("O_NOFOLLOW on a link", fd, open("ln", O_RDONLY | O_NOFOLLOW));
  CKFD("O_NOFOLLOW on a file", fd, open("a", O_RDONLY | O_NOFOLLOW));
  close(fd);
  mkdir("d", 0755);
  symlink("d", "dl");
  CKFD("O_NOFOLLOW through a linked folder", fd, open("dl/x", O_WRONLY | O_CREAT | O_NOFOLLOW, 0644));
  close(fd);
  CKFD("O_TRUNC", fd, open("a", O_WRONLY | O_TRUNC));
  printf("size %lld\n", size_of("a"));
  close(fd);
  put("a", "0123456789");
  CKFD("O_RDONLY|O_TRUNC", fd, open("a", O_RDONLY | O_TRUNC));
  printf("size %lld\n", size_of("a"));
  close(fd);
  put("a", "0123");
  CKFD("O_APPEND", fd, open("a", O_WRONLY | O_APPEND));
  flags("O_APPEND", fd);
  lseek(fd, 0, SEEK_SET);
  CK("append after seek to 0", write(fd, "45", 2));
  CK("offset after", lseek(fd, 0, SEEK_CUR));
  CKFD("second opener", fd2, open("a", O_WRONLY | O_APPEND));
  write(fd2, "AB", 2);
  write(fd, "67", 2);
  write(fd2, "CD", 2);
  printf("a is %s\n", slurp("a"));
  CK("F_SETFL clears append", fcntl(fd, F_SETFL, 0));
  lseek(fd, 0, SEEK_SET);
  write(fd, "__", 2);
  printf("a is %s\n", slurp("a"));
  CK("F_SETFL sets append", fcntl(fd, F_SETFL, O_APPEND));
  lseek(fd, 0, SEEK_SET);
  write(fd, "zz", 2);
  printf("a is %s\n", slurp("a"));
  close(fd);
  close(fd2);
  struct { const char *n; int f; } f[] = {
    {"O_NONBLOCK", O_NONBLOCK}, {"O_NDELAY", O_NDELAY}, {"O_SYNC", O_SYNC}, {"O_DSYNC", O_DSYNC}, {"O_RSYNC", O_RSYNC},
    {"O_NOCTTY", O_NOCTTY}, {"O_LARGEFILE", O_LARGEFILE}, {"O_NOATIME", O_NOATIME}, {"O_CLOEXEC", O_CLOEXEC},
  };
  for (unsigned i = 0; i < sizeof f / sizeof *f; i++) {
    put("a", "abc");
    CKFD(f[i].n, fd, open("a", O_RDWR | f[i].f));
    if (fd < 0) continue;
    flags(f[i].n, fd);
    ssize_t r = read(fd, b, 2), w = write(fd, "Z", 1);
    printf("  read %zd write %zd now %s\n", r, w, slurp("a"));
    close(fd);
  }
  // O_DIRECT asks for aligned buffers on some file systems: an aligned one works everywhere it opens.
  put("a", "");
  CKFD("O_DIRECT", fd, open("a", O_RDWR | O_DIRECT));
  if (fd >= 0) {
    static char block[8192] __attribute__((aligned(4096)));
    memset(block, 'q', 4096);
    CK("aligned write", write(fd, block, 4096));
    lseek(fd, 0, SEEK_SET);
    memset(block, 0, 4096);
    CK("aligned read", read(fd, block, 4096));
    printf("  got %c%c\n", block[0], block[4095]);
    close(fd);
  }
  CKFD("O_PATH", fd, open("a", O_PATH));
  if (fd >= 0) {
    struct stat s;
    CK("read on O_PATH", read(fd, b, 1));
    CK("write on O_PATH", write(fd, "x", 1));
    CK("lseek on O_PATH", lseek(fd, 0, SEEK_SET));
    CK("fstat on O_PATH", fstat(fd, &s));
    CK("  size", s.st_size);
    CKFD("dup of O_PATH", fd2, dup(fd));
    close(fd2);
    CK("close O_PATH", close(fd));
  }
  CKFD("O_PATH|O_NOFOLLOW on a link", fd, open("ln", O_PATH | O_NOFOLLOW));
  if (fd >= 0) {
    struct stat s;
    fstat(fd, &s);
    printf("  is a link %d\n", S_ISLNK(s.st_mode));
    CK("readlinkat of it", readlinkat(fd, "", b, sizeof b));
    close(fd);
  }
  CKFD("O_PATH missing", fd, open("none", O_PATH));
  CKFD("O_PATH|O_CREAT ignores CREAT", fd, open("none", O_PATH | O_CREAT, 0644));
  CK("  not made", size_of("none"));
  // A folder.
  CKFD("folder O_RDONLY", fd, open("d", O_RDONLY));
  CK("read of a folder", read(fd, b, 1));
  close(fd);
  CKFD("folder O_WRONLY", fd, open("d", O_WRONLY));
  CKFD("folder O_RDWR", fd, open("d", O_RDWR));
  CKFD("folder O_CREAT", fd, open("d", O_RDONLY | O_CREAT, 0644));
  CKFD("folder O_TRUNC", fd, open("d", O_RDONLY | O_TRUNC));
  CKFD("O_DIRECTORY on a folder", fd, open("d", O_RDONLY | O_DIRECTORY));
  close(fd);
  CKFD("O_DIRECTORY on a file", fd, open("a", O_RDONLY | O_DIRECTORY));
  // openat.
  int dir = open("d", O_RDONLY | O_DIRECTORY);
  CKFD("openat in a folder", fd, openat(dir, "in", O_WRONLY | O_CREAT, 0644));
  close(fd);
  CK("  it is there", size_of("d/in"));
  CKFD("openat ..", fd, openat(dir, "../a", O_RDONLY));
  close(fd);
  CKFD("openat AT_FDCWD", fd, openat(AT_FDCWD, "a", O_RDONLY));
  CKFD("openat absolute ignores a bad fd", fd2, openat(999, "/dev/null", O_RDONLY));
  close(fd2);
  CKFD("openat bad fd", fd2, openat(999, "a", O_RDONLY));
  CKFD("openat a file as folder", fd2, openat(fd, "a", O_RDONLY));
  close(fd);
  CKFD("openat empty", fd2, openat(dir, "", O_RDONLY));
  CK("rename the folder", rename("d", "d2"));
  CKFD("openat after the folder was renamed", fd, openat(dir, "in", O_RDONLY));
  close(fd);
  CKFD("create after the rename", fd, openat(dir, "new", O_WRONLY | O_CREAT, 0644));
  close(fd);
  CK("  in the renamed one", size_of("d2/new"));
  CK("  no old one", size_of("d/new"));
  mkdir("d", 0755);
  CKFD("a new folder under the old name is not it", fd, openat(dir, "in", O_RDONLY));
  close(fd);
  unlink("d2/in"); unlink("d2/new"); unlink("d2/x");
  CK("remove the open folder", rmdir("d2"));
  CKFD("openat in a removed folder", fd, openat(dir, "in", O_RDONLY));
  CKFD("create in a removed folder", fd, openat(dir, "z", O_WRONLY | O_CREAT, 0644));
  close(dir);
  // creat.
  put("c", "longer text");
  CKFD("creat over a file", fd, creat("c", 0644));
  flags("creat", fd);
  printf("size %lld\n", size_of("c"));
  CK("read after creat", read(fd, b, 1));
  CK("posix_close", posix_close(fd, 0));
  CK("posix_close again", posix_close(fd, 0));
  CKFD("creat in a missing folder", fd, creat("no/c", 0644));
  // Lowest free number.
  int x = open("a", O_RDONLY), y = open("a", O_RDONLY), z = open("a", O_RDONLY);
  close(y);
  int again = open("a", O_RDONLY);
  printf("lowest reused %d\n", again == y);
  close(x); close(z); close(again);
  // Across exec.
  int keep = open("a", O_RDONLY), drop = open("a", O_RDONLY | O_CLOEXEC);
  char one[16], two[16];
  snprintf(one, sizeof one, "%d", drop);
  snprintf(two, sizeof two, "%d", keep);
  fflush(stdout);
  execl("/proc/self/exe", argv[0], "after", one, two, (char *)0);
  CK("exec", -1);
  return 0;
}
