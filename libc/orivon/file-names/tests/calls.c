// The file calls under the WASIX names the table lists, each by the C function that makes it, with its ordinary errors.
// covers: w:fd_read w:fd_pread w:fd_write w:fd_pwrite w:fd_seek w:fd_tell w:fd_close w:fd_sync w:fd_datasync w:fd_filestat_set_size w:fd_fdstat_get w:fd_prestat_get w:fd_prestat_dir_name w:path_create_directory w:path_rename w:path_unlink_file w:path_open w:path_open2 w:fd_fdstat_set_flags w:fd_allocate w:fd_advise
#include <fcntl.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/uio.h>
#include <unistd.h>
#include "say.h"
static char big[1 << 20], back[1 << 20];
int main(void) {
  char x[64] = {0}, y[64] = {0};
  int fd = open("f", O_CREAT | O_EXCL | O_RDWR, 0644); R("open excl again", open("f", O_CREAT | O_EXCL | O_RDWR, 0644));
  R("write", write(fd, "hello world", 11)); R("write 0", write(fd, x, 0)); R("tell", lseek(fd, 0, SEEK_CUR)); R("seek set", lseek(fd, 2, SEEK_SET)); R("read", read(fd, x, 3)); printf("got: %s\n", x);
  R("seek end", lseek(fd, -5, SEEK_END)); R("seek cur", lseek(fd, -1, SEEK_CUR)); R("seek negative", lseek(fd, -1, SEEK_SET)); R("seek whence", lseek(fd, 0, 9)); R("offset kept", lseek(fd, 0, SEEK_CUR));
  R("seek far", lseek(fd, 1000, SEEK_SET)); R("read past end", read(fd, x, 3)); R("size unchanged", lseek(fd, 0, SEEK_END));
  memset(x, 0, 64); R("pread", pread(fd, x, 5, 6)); printf("got: %s\n", x); R("offset kept", lseek(fd, 0, SEEK_CUR)); R("pread negative", pread(fd, x, 1, -1)); R("pread past", pread(fd, x, 5, 100));
  R("pwrite", pwrite(fd, "W", 1, 6)); R("pwrite gap", pwrite(fd, "!", 1, 20)); R("size", lseek(fd, 0, SEEK_END)); memset(x, 0, 64); R("read all", pread(fd, x, 63, 0)); printf("got: %s zeros %d\n", x, !x[11] && !x[19] && x[20] == '!'); R("pwrite negative", pwrite(fd, "W", 1, -2));
  { struct iovec v[3] = {{"ab", 2}, {"", 0}, {"cd", 2}}; lseek(fd, 0, SEEK_SET); R("writev", writev(fd, v, 3)); char p[3] = {0}, q[3] = {0}; struct iovec r[2] = {{p, 2}, {q, 2}}; lseek(fd, 0, SEEK_SET); R("readv", readv(fd, r, 2)); printf("got: %s %s\n", p, q);
    R("pwritev", pwritev(fd, v, 3, 30)); R("preadv", preadv(fd, r, 2, 30)); printf("got: %s %s\n", p, q); R("readv negative count", readv(fd, r, -1)); }
  R("fsync", fsync(fd)); R("fdatasync", fdatasync(fd)); R("fsync closed", fsync(99)); R("fdatasync closed", fdatasync(99));
  { int p[2]; pipe(p); R("fsync pipe", fsync(p[0])); R("seek pipe", lseek(p[0], 0, SEEK_CUR)); R("pread pipe", pread(p[0], x, 1, 0)); R("ftruncate pipe", ftruncate(p[0], 0)); R("fallocate pipe", posix_fallocate(p[1], 0, 1) != 0); printf("fadvise pipe: %s\n", en(posix_fadvise(p[0], 0, 0, POSIX_FADV_NORMAL))); close(p[0]); close(p[1]); }
  R("ftruncate shrink", ftruncate(fd, 4)); R("size", lseek(fd, 0, SEEK_END)); R("ftruncate grow", ftruncate(fd, 10)); R("size", lseek(fd, 0, SEEK_END)); memset(x, 'q', 10); pread(fd, x, 10, 0); printf("grown zeros: %d\n", !x[4] && !x[9]); R("ftruncate negative", ftruncate(fd, -1)); R("ftruncate closed", ftruncate(99, 0));
  { int ro = open("f", O_RDONLY), wo = open("f", O_WRONLY); R("write read-only", write(ro, "a", 1)); R("read write-only", read(wo, x, 1)); R("ftruncate read-only", ftruncate(ro, 0)); R("pwrite read-only", pwrite(ro, "a", 1, 0)); R("fallocate read-only", posix_fallocate(ro, 0, 100) == EBADF); close(ro); close(wo); }
  R("fallocate", posix_fallocate(fd, 5, 100)); R("size", lseek(fd, 0, SEEK_END)); R("fallocate inside", posix_fallocate(fd, 0, 1)); R("size", lseek(fd, 0, SEEK_END)); printf("fallocate len 0: %s\n", en(posix_fallocate(fd, 0, 0))); printf("fallocate negative: %s\n", en(posix_fallocate(fd, -1, 5))); printf("fallocate closed: %s\n", en(posix_fallocate(99, 0, 5))); memset(x, 0, 8); pread(fd, x, 3, 0); printf("data kept: %s\n", x);
  for (int a = 0; a <= 5; a++) printf("fadvise %d: %d\n", a, posix_fadvise(fd, 0, 0, a)); printf("fadvise bad advice: %s\n", en(posix_fadvise(fd, 0, 0, 77))); printf("fadvise closed: %s\n", en(posix_fadvise(99, 0, 0, 0)));
  R("close", close(fd)); R("close again", close(fd)); R("read closed", read(fd, x, 1)); R("write closed", write(fd, "a", 1)); R("close -1", close(-1));
  // Flags: append, and nonblocking on a pipe, set after the open.
  fd = open("f", O_WRONLY | O_TRUNC); write(fd, "12345", 5); fcntl(fd, F_SETFL, O_APPEND); lseek(fd, 0, SEEK_SET); write(fd, "6", 1); R("append at end", lseek(fd, 0, SEEK_CUR)); fcntl(fd, F_SETFL, 0); lseek(fd, 0, SEEK_SET); write(fd, "0", 1); R("then at start", lseek(fd, 0, SEEK_CUR)); close(fd);
  // Large.
  for (int i = 0; i < 1 << 20; i++) big[i] = i * 7; fd = open("big", O_CREAT | O_RDWR | O_TRUNC, 0644); R("write 1M", write(fd, big, sizeof big)); lseek(fd, 0, SEEK_SET); { size_t n = 0; ssize_t r; while ((r = read(fd, back + n, sizeof back - n)) > 0) n += r; R("read 1M", n); } printf("same: %d\n", !memcmp(big, back, sizeof big)); close(fd);
  // Folders and names.
  R("mkdir", mkdir("d", 0755)); R("mkdir again", mkdir("d", 0755)); R("mkdir no parent", mkdir("x/y", 0755)); R("mkdir under file", mkdir("f/y", 0755)); R("mkdir empty", mkdir("", 0755)); R("mkdir slash", mkdir("d2/", 0755));
  close(open("d/a", O_CREAT | O_WRONLY, 0644)); R("rename", rename("d/a", "d2/b")); R("rename gone", rename("d/a", "d2/c")); R("rename same", rename("d2/b", "d2/b")); R("rename file over folder", rename("d2/b", "d")); R("rename folder over file", rename("d", "f")); R("rename folder over empty", rename("d2", "d") ); R("rename folder over full", (mkdir("e", 0755), rename("e", "d"))); R("rename into itself", rename("d", "d/in"));
  R("unlink", unlink("d/b")); R("unlink again", unlink("d/b")); R("unlink folder", unlink("e")); R("rmdir file", rmdir("f")); R("rmdir empty", rmdir("e")); R("rmdir dot", rmdir("."));
  R("open folder for writing", open("d", O_WRONLY)); R("open folder trunc", open("d", O_RDONLY | O_TRUNC)); R("open file as folder", open("f", O_RDONLY | O_DIRECTORY)); R("open slash after file", open("f/", O_RDONLY)); R("open nothing", open("", O_RDONLY)); R("open nofile", open("nofile", O_RDONLY));
  { char n[400]; memset(n, 'n', 300); n[300] = 0; R("long name", open(n, O_CREAT | O_WRONLY, 0644)); n[255] = 0; int f = open(n, O_CREAT | O_WRONLY, 0644); R("name 255", f >= 0); close(f); R("unlink 255", unlink(n)); }
  { int dir = open("d", O_RDONLY | O_DIRECTORY); R("openat", openat(dir, "at", O_CREAT | O_WRONLY, 0644) >= 0); R("exists", access("d/at", F_OK)); R("read a folder", read(dir, x, 1)); R("renameat", renameat(dir, "at", AT_FDCWD, "out")); R("unlinkat", unlinkat(AT_FDCWD, "out", 0)); R("mkdirat", mkdirat(dir, "md", 0755)); R("unlinkat dir", unlinkat(dir, "md", AT_REMOVEDIR)); R("openat bad", openat(99, "a", O_RDONLY)); R("openat on file", openat(open("f", O_RDONLY), "a", O_RDONLY)); }
  { int i, n = 0; static int f[600]; for (i = 0; i < 600; i++) { f[i] = open("f", O_RDONLY); if (f[i] < 0) break; n++; } printf("600 opens: %d\n", n); for (i = 0; i < n; i++) close(f[i]); }
  return 0;
}
