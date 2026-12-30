// read, write and their positioned and vectored forms; lseek; sizes and holes; the flushing and advising calls.
// covers: f:read f:write f:pread f:pwrite f:readv f:writev f:preadv f:pwritev f:preadv2 f:pwritev2 f:lseek f:ftruncate f:truncate f:posix_fallocate f:fallocate f:posix_fadvise f:readahead f:fsync f:fdatasync f:sync f:syncfs f:sync_file_range
#include "t.h"
#include <sys/uio.h>
#include <limits.h>

static void ret(const char *what, int r) { printf("%s -> %s\n", what, r ? en(r) : "0"); }
#define RET(what, call) ret(what, call)
static void dump(const char *what, const char *path) {
  int fd = open(path, O_RDONLY);
  unsigned char b[64];
  ssize_t n = read(fd, b, sizeof b);
  printf("%s [%lld] ", what, size_of(path));
  for (ssize_t i = 0; i < n; i++) putchar(b[i] ? b[i] : '.');
  putchar('\n');
  close(fd);
}

int main(void) {
  char b[128] = {0}, c[64] = {0};
  int fd = open("f", O_RDWR | O_CREAT | O_TRUNC, 0644);
  CK("write 0 to empty", write(fd, "x", 0));
  CK("size", size_of("f"));
  CK("write", write(fd, "0123456789", 10));
  CK("lseek cur", lseek(fd, 0, SEEK_CUR));
  CK("lseek set 3", lseek(fd, 3, SEEK_SET));
  CK("read 4", read(fd, b, 4)); printf("  %.4s\n", b);
  CK("lseek end -2", lseek(fd, -2, SEEK_END));
  CK("short read at end", read(fd, b, 100)); printf("  %.2s\n", b);
  CK("read at end", read(fd, b, 100));
  CK("read 0 at end", read(fd, b, 0));
  CK("lseek past end", lseek(fd, 20, SEEK_SET));
  CK("read past end", read(fd, b, 10));
  CK("size unchanged by seek", size_of("f"));
  CK("write 0 past end", write(fd, b, 0));
  CK("size unchanged by empty write", size_of("f"));
  CK("write after hole", write(fd, "ab", 2));
  dump("hole", "f");
  CK("lseek negative", lseek(fd, -1, SEEK_SET));
  CK("lseek cur negative", lseek(fd, -100, SEEK_CUR));
  CK("offset kept", lseek(fd, 0, SEEK_CUR));
  CK("lseek bad whence", lseek(fd, 0, 99));
  CK("lseek bad fd", lseek(99, 0, SEEK_SET));
  CK("SEEK_DATA 0", lseek(fd, 0, SEEK_DATA));
  CK("SEEK_HOLE 0", lseek(fd, 0, SEEK_HOLE));
  CK("SEEK_DATA past end", lseek(fd, 100, SEEK_DATA));
  CK("SEEK_HOLE at end", lseek(fd, 22, SEEK_HOLE));
  // Positioned calls leave the offset.
  lseek(fd, 1, SEEK_SET);
  CK("pread", pread(fd, b, 4, 2)); printf("  %.4s\n", b);
  CK("pwrite", pwrite(fd, "XY", 2, 0));
  CK("offset kept", lseek(fd, 0, SEEK_CUR));
  CK("pread past end", pread(fd, b, 4, 100));
  CK("pread short", pread(fd, b, 10, 20));
  CK("pread negative", pread(fd, b, 1, -1));
  CK("pwrite negative", pwrite(fd, b, 1, -1));
  CK("pwrite 0 far", pwrite(fd, b, 0, 1000));
  CK("size", size_of("f"));
  CK("pwrite past end", pwrite(fd, "Z", 1, 30));
  dump("after pwrite", "f");
  int ap = open("f", O_RDWR | O_APPEND);
  CK("pwrite with O_APPEND appends on Linux", pwrite(ap, "!", 1, 0));
  dump("append pwrite", "f");
  close(ap);
  // Vectored.
  ftruncate(fd, 0);
  lseek(fd, 0, SEEK_SET);
  struct iovec w[4] = {{"ab", 2}, {"", 0}, {"cde", 3}, {"f", 1}};
  CK("writev", writev(fd, w, 4));
  dump("writev", "f");
  CK("writev none", writev(fd, w, 0));
  CK("writev -1", writev(fd, w, -1));
  CK("writev too many", writev(fd, w, IOV_MAX + 1));
  struct iovec bad[2] = {{"a", SSIZE_MAX}, {"b", SSIZE_MAX}};
  CK("writev over SSIZE_MAX", writev(fd, bad, 2));
  lseek(fd, 0, SEEK_SET);
  struct iovec r[3] = {{b, 3}, {c, 0}, {c, 10}};
  memset(b, 0, sizeof b); memset(c, 0, sizeof c);
  CK("readv", readv(fd, r, 3)); printf("  %s|%s\n", b, c);
  CK("readv at end", readv(fd, r, 3));
  memset(b, 0, sizeof b); memset(c, 0, sizeof c);
  CK("preadv", preadv(fd, r, 3, 1)); printf("  %s|%s\n", b, c);
  CK("offset kept", lseek(fd, 0, SEEK_CUR));
  CK("pwritev", pwritev(fd, w, 4, 10));
  dump("pwritev", "f");
  CK("preadv negative", preadv(fd, r, 1, -1));
  CK("pwritev negative", pwritev(fd, w, 1, -1));
  // The v2 forms: -1 is the file's offset.
  lseek(fd, 2, SEEK_SET);
  CK("preadv2 at offset", preadv2(fd, r, 1, -1, 0)); printf("  %.3s\n", b);
  CK("offset moved", lseek(fd, 0, SEEK_CUR));
  CK("pwritev2 at offset", pwritev2(fd, w, 1, -1, 0));
  CK("offset moved", lseek(fd, 0, SEEK_CUR));
  CK("preadv2 positioned", preadv2(fd, r, 1, 0, 0)); printf("  %.3s\n", b);
  CK("RWF_APPEND", pwritev2(fd, w, 1, 0, RWF_APPEND));
  CK("RWF_DSYNC", pwritev2(fd, w, 1, 0, RWF_DSYNC));
  CK("RWF_SYNC", pwritev2(fd, w, 1, 0, RWF_SYNC));
  CK("RWF_HIPRI", preadv2(fd, r, 1, 0, RWF_HIPRI));
  CK("RWF_NOWAIT read", preadv2(fd, r, 1, 0, RWF_NOWAIT));
  CK("RWF bad read", preadv2(fd, r, 1, 0, 0x4000));
  CK("RWF bad write", pwritev2(fd, w, 1, 0, 0x4000));
  CK("preadv2 -2", preadv2(fd, r, 1, -2, 0));
  dump("v2", "f");
  // Sizes.
  CK("ftruncate grow", ftruncate(fd, 40));
  dump("grown", "f");
  CK("ftruncate shrink", ftruncate(fd, 3));
  CK("ftruncate grow again", ftruncate(fd, 8));
  dump("zeros again", "f");
  CK("ftruncate negative", ftruncate(fd, -1));
  CK("truncate", truncate("f", 5));
  dump("truncate", "f");
  CK("truncate grow", truncate("f", 9));
  CK("truncate negative", truncate("f", -1));
  CK("truncate missing", truncate("none", 1));
  mkdir("d", 0755);
  CK("truncate folder", truncate("d", 1));
  CK("truncate empty", truncate("", 1));
  int dfd = open("d", O_RDONLY);
  CK("ftruncate folder", ftruncate(dfd, 1));
  CK("ftruncate bad", ftruncate(99, 1));
  CK("write folder", write(dfd, "x", 1));
  CK("lseek folder", lseek(dfd, 0, SEEK_SET));
  CK("fsync folder", fsync(dfd));
  CK("fdatasync folder", fdatasync(dfd));
  // Flushing and advice.
  CK("fsync", fsync(fd));
  CK("fdatasync", fdatasync(fd));
  CK("fsync bad", fsync(99));
  CK("fdatasync bad", fdatasync(99));
  int ro = open("f", O_RDONLY);
  CK("fsync read only", fsync(ro));
  sync();
  CK("sync errno", errno);
  CK("syncfs", syncfs(fd));
  CK("syncfs bad", syncfs(99));
  CK("sync_file_range", sync_file_range(fd, 0, 0, SYNC_FILE_RANGE_WRITE));
  CK("sync_file_range bad flag", sync_file_range(fd, 0, 0, 0x100));
  CK("sync_file_range negative", sync_file_range(fd, -1, 0, 0));
  CK("sync_file_range bad", sync_file_range(99, 0, 0, 0));
  RET("fadvise", posix_fadvise(fd, 0, 0, POSIX_FADV_SEQUENTIAL));
  RET("fadvise dontneed", posix_fadvise(fd, 0, 100, POSIX_FADV_DONTNEED));
  RET("fadvise bad advice", posix_fadvise(fd, 0, 0, 99));
  RET("fadvise bad fd", posix_fadvise(99, 0, 0, 0));
  RET("fadvise negative len", posix_fadvise(fd, 0, -1, 0));
  CK("readahead", readahead(fd, 0, 100));
  CK("readahead bad", readahead(99, 0, 1));
  CK("readahead write only", readahead(open("f", O_WRONLY), 0, 1));
  dump("untouched", "f");
  // Room given ahead.
  RET("posix_fallocate grow", posix_fallocate(fd, 0, 20));
  CK("size", size_of("f"));
  RET("posix_fallocate inside", posix_fallocate(fd, 0, 1));
  CK("size", size_of("f"));
  RET("posix_fallocate 0 len", posix_fallocate(fd, 0, 0));
  RET("posix_fallocate negative", posix_fallocate(fd, -1, 1));
  RET("posix_fallocate bad", posix_fallocate(99, 0, 1));
  RET("posix_fallocate folder", posix_fallocate(dfd, 0, 1));
  dump("kept", "f");
  pwrite(fd, "0123456789ABCDEFGHIJ", 20, 0);
  CK("fallocate 0", fallocate(fd, 0, 25, 5));
  CK("size", size_of("f"));
  CK("fallocate keep size", fallocate(fd, FALLOC_FL_KEEP_SIZE, 100, 5));
  CK("size", size_of("f"));
  CK("punch hole", fallocate(fd, FALLOC_FL_PUNCH_HOLE | FALLOC_FL_KEEP_SIZE, 2, 4));
  dump("punched", "f");
  CK("punch without keep", fallocate(fd, FALLOC_FL_PUNCH_HOLE, 0, 1));
  CK("zero range", fallocate(fd, FALLOC_FL_ZERO_RANGE, 8, 30));
  dump("zeroed", "f");
  CK("zero range keep", fallocate(fd, FALLOC_FL_ZERO_RANGE | FALLOC_FL_KEEP_SIZE, 30, 30));
  CK("size", size_of("f"));
  CK("fallocate len 0", fallocate(fd, 0, 0, 0));
  CK("fallocate negative", fallocate(fd, 0, -1, 4));
  CK("fallocate bad mode", fallocate(fd, 0x1000, 0, 1));
  CK("fallocate bad fd", fallocate(99, 0, 0, 1));
  // Ends of pipes have no place to be at.
  int p[2];
  pipe(p);
  CK("lseek pipe", lseek(p[0], 0, SEEK_CUR));
  CK("pread pipe", pread(p[0], b, 1, 0));
  CK("pwrite pipe", pwrite(p[1], b, 1, 0));
  CK("ftruncate pipe", ftruncate(p[1], 1));
  CK("fsync pipe", fsync(p[1]));
  RET("fadvise pipe", posix_fadvise(p[0], 0, 0, 0));
  CK("writev pipe", writev(p[1], w, 4));
  CK("readv pipe", readv(p[0], r, 3));
  CK("preadv2 pipe -1", (write(p[1], "q", 1), preadv2(p[0], r, 1, -1, 0)));
  CK("write 0 to pipe", write(p[1], b, 0));
  close(p[0]);
  return 0;
}
