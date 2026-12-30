// The open flags beyond WASI's: a descriptor that only names (O_PATH), and a file with no name until linked (O_TMPFILE).
// build: eh
// covers: f:fchdir f:fcntl f:linkat f:open f:openat f:read f:write
#define _GNU_SOURCE
#include "errname.h"
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef F_DUPFD_QUERY
#define F_DUPFD_QUERY 1027
#endif

static const char *err(long result) { return result < 0 ? errname(errno) : "ok"; }

int main(void) {
  chdir("/tmp");
  unlink("opens/file"); unlink("opens/linked"); unlink("opens/link"); rmdir("opens");
  mkdir("opens", 0755);
  int f = open("opens/file", O_CREAT | O_WRONLY, 0644);
  write(f, "12345", 5);
  close(f);
  symlink("file", "opens/link");

  int dir = open("opens", O_PATH | O_DIRECTORY);
  int path = openat(dir, "file", O_PATH);
  char buf[16];
  struct stat st;
  printf("path open %s\n", err(path));
  printf("read %s\n", err(read(path, buf, 1)));
  printf("write %s\n", err(write(path, "x", 1)));
  int got = fstat(path, &st);
  printf("fstat %s %ld\n", err(got), (long)st.st_size);
  printf("openat the dir %s\n", err(openat(dir, "file", O_RDONLY)));
  int link = openat(dir, "link", O_PATH | O_NOFOLLOW);
  fstat(link, &st);
  printf("link itself %d\n", S_ISLNK(st.st_mode) != 0);
  printf("fchdir a path dir %s\n", err(fchdir(dir)));
  chdir("/tmp");
  printf("path of nothing %s\n", err(open("opens/none", O_PATH)));
  printf("path dir on file %s\n", err(open("opens/file", O_PATH | O_DIRECTORY)));

  int tmp = open("opens", O_TMPFILE | O_RDWR, 0600);
  printf("tmpfile %s\n", err(tmp));
  write(tmp, "content", 7);
  int count = 0;
  char command[64];
  fstat(tmp, &st);
  printf("links %d size %ld\n", (int)st.st_nlink, (long)st.st_size);
  snprintf(command, sizeof command, "/proc/self/fd/%d", tmp);
  printf("linkat %s\n", err(linkat(AT_FDCWD, command, AT_FDCWD, "opens/linked", AT_SYMLINK_FOLLOW)));
  write(tmp, "!", 1);
  close(tmp);
  int back = open("opens/linked", O_RDONLY);
  int n = read(back, buf, sizeof buf);
  printf("linked reads %d %.*s\n", n, n, buf);
  close(back);
  printf("tmpfile read only %s\n", err(open("opens", O_TMPFILE | O_RDONLY, 0600)));
  printf("tmpfile on a file %s\n", err(open("opens/file", O_TMPFILE | O_RDWR, 0600)));

  printf("noatime %s\n", err(open("opens/file", O_RDONLY | O_NOATIME)));
  printf("direct %s\n", err(open("opens/file", O_RDONLY | O_DIRECT)));
  printf("ndelay %s\n", err(open("opens/file", O_RDONLY | O_NDELAY | O_LARGEFILE | O_ASYNC)));
  int a = open("opens/file", O_RDONLY);
  int b = dup(a), c = open("opens/file", O_RDONLY);
  printf("same %d other %d\n", fcntl(a, F_DUPFD_QUERY, b), fcntl(a, F_DUPFD_QUERY, c));
  printf("unknown %s\n", err(fcntl(a, 5000)));
  (void)count;
  return 0;
}
