// What a file says of itself: the stat calls and their errors, access, and the calls that change owner, mode and times.
// covers: f:stat f:fstat f:lstat f:fstatat f:statx f:access f:faccessat f:eaccess f:euidaccess f:chmod f:fchmod f:fchmodat f:lchmod f:umask f:chown f:lchown f:fchown f:fchownat
#include "t.h"
#include <sys/sysmacros.h>

static void show(const char *what, const struct stat *s) {
  printf("%s: %s size %lld links %d uid-mine %d gid-mine %d blksize %d\n", what,
         S_ISREG(s->st_mode) ? "file" : S_ISDIR(s->st_mode) ? "dir" : S_ISLNK(s->st_mode) ? "link" : S_ISFIFO(s->st_mode) ? "fifo" : S_ISCHR(s->st_mode) ? "chr" : S_ISSOCK(s->st_mode) ? "sock" : "?",
         (long long)s->st_size, (int)s->st_nlink, s->st_uid == getuid(), s->st_gid == getgid(), s->st_blksize > 0);
}

int main(void) {
  struct stat s, t;
  put("f", "12345");
  mkdir("d", 0755);
  symlink("f", "l");
  CK("stat", stat("f", &s)); show("f", &s);
  CK("lstat", lstat("l", &s)); show("l", &s);
  CK("stat link", stat("l", &s)); show("l followed", &s);
  CK("lstat slash", lstat("l/", &s));
  CK("stat dir", stat("d", &s)); printf("  dir %d\n", S_ISDIR(s.st_mode));
  int fd = open("f", O_RDONLY), d = open("d", O_RDONLY);
  CK("fstat", fstat(fd, &s)); show("fd", &s);
  stat("f", &t);
  printf("same ino %d same dev %d\n", s.st_ino == t.st_ino, s.st_dev == t.st_dev);
  stat("d", &t);
  printf("other ino %d\n", s.st_ino != t.st_ino);
  CK("fstat bad", fstat(99, &s));
  CK("fstat stdin", fstat(0, &s) == 0 ? 0 : -1);
  CK("stat missing", stat("none", &s));
  CK("stat through file", stat("f/x", &s));
  CK("fstatat", fstatat(AT_FDCWD, "f", &s, 0)); show("at", &s);
  CK("fstatat nofollow", fstatat(AT_FDCWD, "l", &s, AT_SYMLINK_NOFOLLOW)); show("at l", &s);
  CK("fstatat in a folder", fstatat(d, "../f", &s, 0));
  CK("fstatat empty", fstatat(fd, "", &s, AT_EMPTY_PATH)); show("empty", &s);
  CK("fstatat empty no flag", fstatat(fd, "", &s, 0));
  CK("fstatat bad fd", fstatat(99, "f", &s, 0));
  CK("fstatat file fd", fstatat(fd, "f", &s, 0));
  CK("fstatat bad flag", fstatat(AT_FDCWD, "f", &s, 0x40000));
  struct statx x;
  CK("statx", statx(AT_FDCWD, "f", 0, STATX_BASIC_STATS, &x));
  printf("  size %lld reg %d links %d mask basic %d\n", (long long)x.stx_size, S_ISREG(x.stx_mode), (int)x.stx_nlink, (x.stx_mask & STATX_BASIC_STATS) == STATX_BASIC_STATS);
  fstat(fd, &s);
  printf("  agrees ino %d mtime %d dev %d\n", x.stx_ino == s.st_ino, x.stx_mtime.tv_sec == s.st_mtim.tv_sec && x.stx_mtime.tv_nsec == s.st_mtim.tv_nsec, makedev(x.stx_dev_major, x.stx_dev_minor) == s.st_dev);
  CK("statx link", statx(AT_FDCWD, "l", AT_SYMLINK_NOFOLLOW, STATX_TYPE, &x)); printf("  link %d\n", S_ISLNK(x.stx_mode));
  CK("statx empty", statx(fd, "", AT_EMPTY_PATH, STATX_SIZE, &x)); printf("  %lld\n", (long long)x.stx_size);
  CK("statx missing", statx(AT_FDCWD, "none", 0, 0, &x));
  CK("statx bad mask", statx(AT_FDCWD, "f", 0, 0x80000000U, &x));
  CK("statx bad flags", statx(AT_FDCWD, "f", AT_STATX_SYNC_TYPE, 0, &x));
  // Access.
  int modes[] = {F_OK, R_OK, W_OK, R_OK | W_OK};
  for (int i = 0; i < 4; i++) {
    printf("mode %d\n", modes[i]);
    CK(" access", access("f", modes[i]));
    CK(" faccessat", faccessat(AT_FDCWD, "f", modes[i], 0));
    CK(" eaccess", eaccess("f", modes[i]));
    CK(" euidaccess", euidaccess("f", modes[i]));
  }
  CK("access dir X", access("d", X_OK));
  CK("access missing", access("none", F_OK));
  CK("access bad mode", access("f", 8));
  CK("access empty", access("", F_OK));
  CK("faccessat in folder", faccessat(d, "../f", R_OK, AT_EACCESS));
  CK("faccessat nofollow on dangling", (symlink("gone", "g"), faccessat(AT_FDCWD, "g", F_OK, AT_SYMLINK_NOFOLLOW)));
  CK("faccessat follow dangling", faccessat(AT_FDCWD, "g", F_OK, 0));
  CK("faccessat bad fd", faccessat(99, "f", F_OK, 0));
  CK("faccessat bad flag", faccessat(AT_FDCWD, "f", F_OK, 0x40000));
  CK("eaccess missing", eaccess("none", F_OK));
  CK("euidaccess missing", euidaccess("none", F_OK));
  // Mode bits: saying yes, and the errors of a file that is not there.
  CK("chmod", chmod("f", 0600));
  CK("fchmod", fchmod(fd, 0755));
  CK("fchmodat", fchmodat(AT_FDCWD, "f", 0644, 0));
  CK("fchmodat in folder", fchmodat(d, "../f", 0644, 0));
  CK("lchmod of a file", lchmod("f", 0644));
  CK("chmod folder", chmod("d", 0755));
  CK("chmod missing", chmod("none", 0644));
  CK("fchmod bad", fchmod(99, 0644));
  CK("fchmodat missing", fchmodat(AT_FDCWD, "none", 0644, 0));
  CK("lchmod missing", lchmod("none", 0644));
  CK("fchmodat bad flag", fchmodat(AT_FDCWD, "f", 0644, 0x40000));
  int old = umask(027);
  printf("umask was %d\n", old >= 0);
  printf("umask now %#o\n", umask(old));
  CK("umask again", umask(022) == old);
  // Owners: to the one a file has, and to nothing.
  uid_t u = getuid(); gid_t gr = getgid();
  CK("chown same", chown("f", u, gr));
  CK("chown -1", chown("f", -1, -1));
  CK("lchown", lchown("l", u, gr));
  CK("fchown", fchown(fd, u, gr));
  CK("fchownat", fchownat(AT_FDCWD, "f", u, -1, 0));
  CK("fchownat nofollow", fchownat(d, "../l", -1, gr, AT_SYMLINK_NOFOLLOW));
  CK("chown missing", chown("none", -1, -1));
  CK("lchown missing", lchown("none", -1, -1));
  CK("fchown bad", fchown(99, -1, -1));
  CK("fchownat missing", fchownat(AT_FDCWD, "none", -1, -1, 0));
  return 0;
}
