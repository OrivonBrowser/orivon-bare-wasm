// Hard and symbolic links, linkat, and O_TMPFILE named later.
// covers: f:link f:linkat f:symlink f:symlinkat f:readlink f:readlinkat o:O_TMPFILE
#include "t.h"

int main(void) {
  char b[64] = {0};
  struct stat s, t;
  put("a", "one");
  CK("link", link("a", "h"));
  stat("a", &s); stat("h", &t);
  printf("same %d links %d\n", s.st_ino == t.st_ino, (int)s.st_nlink);
  put("h", "two");
  printf("a is %s\n", slurp("a"));
  CK("link over existing", link("a", "h"));
  CK("link missing", link("none", "x"));
  mkdir("d", 0755);
  CK("link a folder", link("d", "dh"));
  CK("link into a folder", link("a", "d/in"));
  stat("a", &s); printf("links %d\n", (int)s.st_nlink);
  CK("unlink first name", unlink("a"));
  printf("h is %s, d/in is %s\n", slurp("h"), slurp("d/in"));
  stat("h", &s); printf("links %d\n", (int)s.st_nlink);
  CK("rename a link name", rename("d/in", "d/moved"));
  printf("%s\n", slurp("d/moved"));
  CK("symlink", symlink("h", "sl"));
  CK("symlink exists", symlink("h", "sl"));
  CK("symlink over a file", symlink("h", "h"));
  CK("link of a symlink links the link", link("sl", "sl2"));
  lstat("sl2", &s); printf("sl2 is link %d links %d\n", S_ISLNK(s.st_mode), (int)s.st_nlink);
  CK("linkat follow", linkat(AT_FDCWD, "sl", AT_FDCWD, "hard", AT_SYMLINK_FOLLOW));
  lstat("hard", &s); printf("hard is file %d\n", S_ISREG(s.st_mode));
  CK("linkat no follow", linkat(AT_FDCWD, "sl", AT_FDCWD, "hard2", 0));
  lstat("hard2", &s); printf("hard2 is link %d\n", S_ISLNK(s.st_mode));
  CK("linkat bad flag", linkat(AT_FDCWD, "h", AT_FDCWD, "q", 0x4000));
  int dir = open("d", O_RDONLY);
  CK("linkat between folders", linkat(AT_FDCWD, "h", dir, "there", 0));
  printf("%s\n", slurp("d/there"));
  CK("linkat bad fd", linkat(99, "h", dir, "q", 0));
  CK("symlinkat", symlinkat("there", dir, "rel"));
  printf("%s\n", slurp("d/rel"));
  CK("symlinkat bad fd", symlinkat("x", 99, "y"));
  CK("readlinkat", readlinkat(dir, "rel", b, sizeof b)); printf("  %s\n", b);
  memset(b, 0, sizeof b);
  CK("readlinkat AT_FDCWD", readlinkat(AT_FDCWD, "sl", b, sizeof b)); printf("  %s\n", b);
  CK("readlinkat of a folder", readlinkat(dir, ".", b, sizeof b));
  CK("readlink", readlink("sl", b, sizeof b));
  CK("symlink to folder", symlink("d", "dl"));
  printf("through it %s\n", slurp("dl/there"));
  CK("symlink to absolute missing", symlink("/no/such", "abs"));
  CK("stat it", stat("abs", &s));
  CK("lstat it", lstat("abs", &s)); printf("  size %lld\n", (long long)s.st_size);
  // A relative target is read from where the link is.
  symlink("../h", "d/up");
  printf("up %s\n", slurp("d/up"));
  CK("write through a link", (put("sl", "three"), 0));
  printf("h is %s\n", slurp("h"));
  // O_TMPFILE: no name, then one.
  int fd = open(".", O_TMPFILE | O_RDWR, 0644);
  CK("O_TMPFILE", fd < 0 ? -1 : 0);
  CK("write", write(fd, "temp", 4));
  CK("read back", pread(fd, b, 4, 0)); printf("  %.4s\n", b);
  fstat(fd, &s); printf("links %d size %lld file %d\n", (int)s.st_nlink, (long long)s.st_size, S_ISREG(s.st_mode));
  char proc[64];
  snprintf(proc, sizeof proc, "/proc/self/fd/%d", fd);
  CK("linkat by /proc/self/fd", linkat(AT_FDCWD, proc, AT_FDCWD, "named", AT_SYMLINK_FOLLOW));
  printf("named %s\n", slurp("named"));
  fstat(fd, &s); printf("links %d\n", (int)s.st_nlink);
  CK("linkat an ordinary file by its descriptor", (snprintf(proc, sizeof proc, "/proc/self/fd/%d", open("h", O_RDONLY)), linkat(AT_FDCWD, proc, AT_FDCWD, "byfd", AT_SYMLINK_FOLLOW)));
  printf("byfd %s\n", slurp("byfd"));
  snprintf(proc, sizeof proc, "/proc/self/fd/%d", fd);
  CK("linkat it twice", linkat(AT_FDCWD, proc, AT_FDCWD, "named2", AT_SYMLINK_FOLLOW));
  close(fd);
  printf("after close %s %s\n", slurp("named"), slurp("named2"));
  fd = open("d", O_TMPFILE | O_WRONLY, 0600);
  CK("O_TMPFILE write only", fd < 0 ? -1 : 0);
  CK("read it", read(fd, b, 1));
  CK("write", write(fd, "w", 1));
  close(fd);
  CKFD("O_TMPFILE read only", fd, open(".", O_TMPFILE | O_RDONLY, 0600));
  CKFD("O_TMPFILE on a file", fd, open("h", O_TMPFILE | O_RDWR, 0600));
  CKFD("O_TMPFILE missing", fd, open("none", O_TMPFILE | O_RDWR, 0600));
  fd = open(".", O_TMPFILE | O_RDWR | O_EXCL, 0600);
  CK("O_TMPFILE|O_EXCL", fd < 0 ? -1 : 0);
  snprintf(proc, sizeof proc, "/proc/self/fd/%d", fd);
  CK("cannot be named", linkat(AT_FDCWD, proc, AT_FDCWD, "no", AT_SYMLINK_FOLLOW));
  close(fd);
  return 0;
}
