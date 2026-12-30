// covers: f:read f:pread f:readv e:EISDIR
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/uio.h>
#include <unistd.h>
static void see (const char *what, long r) { printf("%s: %ld %s\n", what, r, r < 0 ? strerror(errno) : ""); }
int main (void) {
  mkdir("d", 0700); close(open("d/f", O_CREAT | O_WRONLY, 0600));
  int fd = open("d", O_RDONLY); char b[16]; struct iovec v = { b, 4 };
  see("open", fd < 0 ? -1 : 0);
  see("read", read(fd, b, 4)); see("pread", pread(fd, b, 4, 0)); see("readv", readv(fd, &v, 1)); see("read0", read(fd, b, 0));
  FILE *f = fopen("d", "r"); see("fopen", f ? 0 : -1); if (f) { int c = fgetc(f); see("fgetc", c); printf("ferror %d\n", ferror(f) != 0); fclose(f); }
  unlink("d/f"); rmdir("d"); return 0;
}
