// Modes, chmod, access, umask and blocks, held to Linux: the table says they differ, and they do not.
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>
#include "say.h"
int main(void) {
  struct stat a, b; char x[8] = {0};
  int fd = open("m", O_CREAT | O_EXCL | O_WRONLY, 0600); stat("m", &a); T("a regular file", S_ISREG(a.st_mode)); write(fd, "abc", 3); close(fd);
  close(open("m2", O_CREAT | O_WRONLY, 0755)); stat("m2", &b); T("open 0600 and 0755 read the same: the mode is not kept", a.st_mode == b.st_mode);
  R("chmod 0700", chmod("m", 0700)); stat("m", &b); T("chmod changed nothing", a.st_mode == b.st_mode);
  R("chmod no file", chmod("nofile", 0700)); R("fchmod closed", fchmod(99, 0600));
  R("chmod 000", chmod("m", 0)); fd = open("m", O_RDWR); R("open after 000", fd >= 0); R("read", read(fd, x, 3)); R("write", write(fd, "d", 1)); close(fd);
  R("access X of data", access("m", X_OK)); R("access X of nothing", access("nofile", X_OK));
  umask(022); R("umask returns the last", umask(077) == 022); close(open("u", O_CREAT | O_WRONLY, 0666)); stat("u", &a); stat("m2", &b); T("umask did not apply to a file", a.st_mode == b.st_mode); mkdir("ud", 0777); stat("ud", &b); umask(022); mkdir("ud2", 0777); stat("ud2", &a); T("umask did not apply to a folder", a.st_mode == b.st_mode);
  fd = open("big", O_CREAT | O_WRONLY, 0644); for (int i = 0; i < 100; i++) write(fd, "0123456789012345678901234567890123456789", 40); fstat(fd, &a); R("size", a.st_size); R("blocks", a.st_blocks); R("blksize positive", a.st_blksize > 0); close(fd);
  return 0;
}
