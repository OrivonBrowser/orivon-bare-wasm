// covers: f:write f:ftruncate f:fallocate e:ENOSPC e:EDQUOT
// linux: no, needs a volume of 48 MB
// Writes until the site's room is used up: the errno, that nothing already written is damaged, and that writing goes on after room is made.
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static char chunk[1 << 20];
static const char *err(void) { return errno == ENOSPC ? "ENOSPC" : errno == EDQUOT ? "EDQUOT" : errno == EIO ? "EIO" : errno == EFBIG ? "EFBIG" : strerror(errno); }
static int whole(const char *name, int want) {
  int fd = open(name, O_RDONLY), n = 0; ssize_t r; static char got[1 << 20];
  while ((r = read(fd, got, sizeof got)) > 0) { for (ssize_t i = 0; i < r; i++) if (got[i] != (char)want) { close(fd); return -1; } n += r; }
  close(fd); return n;
}

int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  mkdir("full", 0755); chdir("full");
  int keep = open("keep", O_WRONLY | O_CREAT | O_TRUNC, 0644);
  memset(chunk, 'k', sizeof chunk); write(keep, chunk, 3 << 20); close(keep);
  memset(chunk, 'k', sizeof chunk); keep = open("keep", O_WRONLY | O_TRUNC); for (int i = 0; i < 3; i++) write(keep, chunk, sizeof chunk); close(keep);
  memset(chunk, 'f', sizeof chunk);
  int fd = open("fill", O_WRONLY | O_CREAT | O_TRUNC, 0644);
  long long done = 0; ssize_t r = 0; int i;
  for (i = 0; i < 200; i++) { errno = 0; r = write(fd, chunk, sizeof chunk); if (r != sizeof chunk) break; done += r; }
  printf("write stops: %zd %s after %lld MB\n", r, r < 0 ? err() : "short", done >> 20);
  if (r >= 0) { done += r; errno = 0; r = write(fd, chunk, sizeof chunk); printf("next: %zd %s\n", r, r < 0 ? err() : "short"); if (r > 0) done += r; }
  struct stat st; fstat(fd, &st);
  printf("size is what was written: %d\n", st.st_size == done);
  errno = 0; printf("fsync %d %s\n", fsync(fd), errno ? err() : "");
  errno = 0; printf("close %d %s\n", close(fd), errno ? err() : "");
  printf("fill whole: %d\n", whole("fill", 'f') == done);
  printf("keep whole: %d\n", whole("keep", 'k') == 3 << 20);
  errno = 0; int s = open("small", O_WRONLY | O_CREAT, 0644); r = s < 0 ? -1 : write(s, chunk, sizeof chunk); printf("new file: %d write %zd %s\n", s >= 0, r, r < 0 ? err() : ""); close(s);
  /* a safe replacement that does not fit leaves the old file */
  errno = 0; s = open("keep.tmp", O_WRONLY | O_CREAT | O_TRUNC, 0644); r = 0; for (int k = 0; k < 5 && r >= 0; k++) r = write(s, chunk, sizeof chunk); printf("replacement: %s\n", r < 0 ? err() : "fits"); close(s);
  printf("keep still whole: %d\n", whole("keep", 'k') == 3 << 20);
  errno = 0; s = open("keep", O_WRONLY); r = pwrite(s, "KK", 2, 0); printf("overwrite in place: %zd %s\n", r, r < 0 ? err() : ""); if (r == 2) pwrite(s, "kk", 2, 0); close(s);
  errno = 0; s = open("grow", O_WRONLY | O_CREAT, 0644); int t = ftruncate(s, 100 << 20); printf("ftruncate past the room: %d %s\n", t, t ? err() : ""); ftruncate(s, 0); t = posix_fallocate(s, 0, 100 << 20); printf("fallocate past the room: %s\n", t ? (errno = t, err()) : "0"); close(s);
  errno = 0; printf("mkdir %d\n", mkdir("dir", 0755));
  errno = 0; printf("rename %d\n", rename("small", "dir/small"));
  unlink("grow"); unlink("keep.tmp"); printf("unlink fill %d\n", unlink("fill"));
  s = open("after", O_WRONLY | O_CREAT, 0644); r = 0; for (int k = 0; k < 4; k++) r += write(s, chunk, sizeof chunk); printf("after room is made: %zd\n", r); close(s);
  printf("keep at the end: %d\n", whole("keep", 'k') == 3 << 20);
  return 0;
}
