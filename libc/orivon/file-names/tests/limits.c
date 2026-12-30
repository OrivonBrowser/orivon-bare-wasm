// What the table says differs: names, modes, chmod, access, umask, blocks, free space. Each line is what the sentence promises, so the
// expected output is written by hand from the table.
// linux: no, the table says these differ from Linux
// covers: b:9 b:16
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>
#include "say.h"
int main(void) {
  struct stat a, b; char x[8] = {0};
  // In a tab the site's files are the browser's, so both names are two files or one as the computer's disk has it; on Linux two.
  { int u = open("Name", O_CREAT | O_EXCL | O_WRONLY, 0644); write(u, "U", 1); close(u); R("lower case excl", open("name", O_CREAT | O_EXCL | O_WRONLY, 0644) >= 0); }
  int fd;
  { struct statvfs v, w; R("statvfs", statvfs(".", &v)); T("bsize", v.f_bsize > 0 && v.f_frsize > 0); T("free below total", v.f_bfree <= v.f_blocks && v.f_bavail <= v.f_bfree); T("some room", (unsigned long long)v.f_bavail * v.f_frsize > 1000000);
    int f = open("Name", O_RDONLY); R("fstatvfs", fstatvfs(f, &w)); T("same total", v.f_blocks == w.f_blocks); close(f); R("statvfs no file", statvfs("nofile", &v)); R("fstatvfs closed", fstatvfs(99, &v)); }
  return 0;
}
