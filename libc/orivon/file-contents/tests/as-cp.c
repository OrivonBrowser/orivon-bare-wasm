// What `cp --sparse=auto -p` does with a file that has holes: find data with SEEK_DATA and SEEK_HOLE, copy each run with
// copy_file_range, give the size with ftruncate, then the times and the mode.
// covers: f:copy_file_range f:lseek f:ftruncate f:fstat f:futimens f:fchmod o:O_EXCL o:O_NOFOLLOW
#include "t.h"

#define HOLE (1 << 20)
static void source(void) {
  int fd = open("src", O_WRONLY | O_CREAT | O_TRUNC, 0640);
  static char block[65536];
  memset(block, 'A', sizeof block);
  pwrite(fd, block, sizeof block, 0);
  memset(block, 'B', sizeof block);
  pwrite(fd, block, sizeof block, 3 * HOLE);
  ftruncate(fd, 5 * HOLE);
  struct timespec t[2] = {{1111, 5}, {2222, 7}};
  futimens(fd, t);
  close(fd);
}
static long long sum(const char *p) {
  int fd = open(p, O_RDONLY);
  static unsigned char b[65536];
  long long s = 0, at = 0;
  ssize_t n;
  while ((n = read(fd, b, sizeof b)) > 0)
    for (ssize_t i = 0; i < n; i++, at++) s += b[i] * (at % 1000 + 1);
  close(fd);
  return s;
}

int main(void) {
  source();
  int in = open("src", O_RDONLY | O_NOFOLLOW);
  struct stat st;
  fstat(in, &st);
  CK("source size", st.st_size);
  int out = open("dst", O_WRONLY | O_CREAT | O_EXCL, 0600);
  CK("out open", out < 0 ? -1 : 0);
  off_t pos = 0, copied_end = 0;
  int runs = 0, fail = 0;
  for (;;) {
    off_t data = lseek(in, pos, SEEK_DATA);
    if (data < 0) { if (errno != ENXIO) printf("SEEK_DATA %s\n", en(errno)); break; }
    off_t hole = lseek(in, data, SEEK_HOLE);
    if (hole < 0) { printf("SEEK_HOLE %s\n", en(errno)); break; }
    lseek(in, data, SEEK_SET);
    lseek(out, data, SEEK_SET);
    off_t left = hole - data;
    while (left > 0) {
      ssize_t n = copy_file_range(in, NULL, out, NULL, left, 0);
      if (n <= 0) { fail = 1; printf("copy_file_range %zd %s\n", n, en(errno)); break; }
      left -= n;
    }
    if (fail) break;
    copied_end = hole;
    pos = hole;
    runs++;
    if (pos >= st.st_size) break;
  }
  printf("runs %s, copied to %s\n", runs >= 1 ? "some" : "none", copied_end >= 3 * HOLE + 65536 ? "past the last data" : "short");
  CK("ftruncate to size", ftruncate(out, st.st_size));
  struct timespec t[2] = {st.st_atim, st.st_mtim};
  CK("futimens", futimens(out, t));
  CK("fchmod", fchmod(out, st.st_mode & 07777));
  close(in);
  CK("close", close(out));
  CK("size", size_of("dst"));
  printf("same bytes %d\n", sum("src") == sum("dst"));
  stat("dst", &st);
  printf("times kept %d %d\n", st.st_mtim.tv_sec == 2222 && st.st_mtim.tv_nsec == 7, st.st_atim.tv_sec > 1111 - 1);
  return 0;
}
