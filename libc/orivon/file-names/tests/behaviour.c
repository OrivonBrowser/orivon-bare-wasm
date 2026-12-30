// What the table says a file keeps: owner, inode, links, unlink and rename of an open file, times, holes; and what it says is not kept.
// build: fork
// covers: b:1 b:2 b:3 b:4 b:5 b:6 b:7 b:8
#include <dirent.h>
#include <fcntl.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/wait.h>
#include <unistd.h>
#include "say.h"
int main(int argc, char **argv) {
  struct stat a, b; char x[64] = {0};
  // Owner.
  int fd = open("f", O_CREAT | O_EXCL | O_RDWR, 0644); write(fd, "0123456789", 10);
  stat("f", &a); T("owner is me", a.st_uid == geteuid()); T("group is mine", a.st_gid == getegid());
  mkdir("d", 0755); stat("d", &a); T("folder owner", a.st_uid == geteuid() && a.st_gid == getegid());
  R("chown to self", chown("f", geteuid(), getegid())); R("chown keep", chown("f", -1, -1)); T("access rw", !access("f", R_OK | W_OK | F_OK));
  // Inodes.
  close(open("g", O_CREAT | O_WRONLY, 0644)); stat("f", &a); stat("g", &b); T("inodes differ", a.st_ino != b.st_ino && a.st_ino && b.st_ino);
  { static unsigned long long seen[300]; char n[20]; int dup = 0; mkdir("many", 0755);
    for (int i = 0; i < 200; i++) { snprintf(n, 20, "many/%d", i); close(open(n, O_CREAT | O_WRONLY, 0644)); struct stat s; stat(n, &s); seen[i] = s.st_ino; for (int j = 0; j < i; j++) dup += seen[j] == seen[i]; }
    R("duplicates of 200", dup);
    DIR *dp = opendir("many"); struct dirent *e; int same = 0, all = 0; while ((e = readdir(dp))) { if (e->d_name[0] == '.') continue; struct stat s; snprintf(n, 20, "many/%.10s", e->d_name); stat(n, &s); all++; same += s.st_ino == e->d_ino; } closedir(dp); R("listed", all); R("d_ino agrees", same); }
  stat("f", &a); fstat(fd, &b); T("fstat same inode", a.st_ino == b.st_ino && a.st_dev == b.st_dev);
  rename("g", "g2"); stat("g2", &a); rename("g2", "g"); stat("g", &b); T("inode kept over rename", a.st_ino == b.st_ino);
  // Symbolic links.
  R("symlink", symlink("f", "s")); R("readlink", readlink("s", x, sizeof x)); printf("to: %s\n", x);
  lstat("s", &a); T("lstat says link", S_ISLNK(a.st_mode)); R("link size", a.st_size); stat("s", &a); T("stat follows", S_ISREG(a.st_mode) && a.st_size == 10);
  { int s = open("s", O_RDONLY); char y[11] = {0}; read(s, y, 10); printf("through: %s\n", y); close(s); }
  R("nofollow", open("s", O_RDONLY | O_NOFOLLOW)); R("symlink over", symlink("g", "s")); symlink("nowhere", "dang"); R("open dangling", open("dang", O_RDONLY)); R("excl on dangling", open("dang", O_CREAT | O_EXCL | O_WRONLY, 0644));
  { int s = open("dang", O_CREAT | O_WRONLY, 0644); R("create through dangling", s >= 0); close(s); R("target made", access("nowhere", F_OK)); unlink("nowhere"); }
  symlink("loop", "loop"); R("loop", open("loop", O_RDONLY)); symlink("d", "sd"); close(open("d/in", O_CREAT | O_WRONLY, 0644)); R("through folder link", access("sd/in", F_OK));
  symlink("../f", "d/up"); R("relative from folder", access("d/up", F_OK)); { static char full[4096]; R("realpath", realpath("sd/up", full) != NULL); T("realpath ends /f", strlen(full) > 2 && !strcmp(full + strlen(full) - 2, "/f")); }
  unlink("s"); R("unlink removes link only", access("f", F_OK));
  // Deleted but open.
  { int u = open("u", O_CREAT | O_RDWR, 0644); write(u, "keep", 4); R("unlink", unlink("u")); R("gone", access("u", F_OK)); R("write after", write(u, "more", 4)); char y[9] = {0}; R("pread after", pread(u, y, 8, 0)); printf("data: %s\n", y);
    R("fstat after", fstat(u, &a)); R("size", a.st_size); R("nlink", a.st_nlink); R("ftruncate after", ftruncate(u, 2)); fstat(u, &a); R("size now", a.st_size);
    int again = open("u", O_CREAT | O_RDWR, 0644); R("new one empty", lseek(again, 0, SEEK_END)); write(again, "N", 1); R("old unchanged", pread(u, y, 8, 0)); close(again); unlink("u");
    pid_t p = fork(); if (!p) { char z[3] = {0}; pread(u, z, 2, 0); printf("child reads deleted: %s\n", z); fflush(stdout); _exit(0); } waitpid(p, 0, 0); close(u); }
  // Rename over an open file.
  { int t = open("t", O_CREAT | O_RDWR, 0644); write(t, "old", 3); int n = open("n", O_CREAT | O_RDWR, 0644); write(n, "newer", 5);
    R("rename over", rename("n", "t")); char y[9] = {0}; pread(t, y, 8, 0); printf("open one still: %s\n", y); memset(y, 0, 9); int r = open("t", O_RDONLY); read(r, y, 8); printf("name now: %s\n", y); close(r);
    write(t, "X", 1); write(n, "!", 1); r = open("t", O_RDONLY); memset(y, 0, 9); read(r, y, 8); printf("after writes: %s\n", y); close(r); close(t); close(n); }
  // Modification time.
  { struct timespec ts[2] = {{111111111, 222000000}, {1234567890, 123000000}}; R("utimensat", utimensat(AT_FDCWD, "f", ts, 0)); stat("f", &a); R("mtime", a.st_mtim.tv_sec); R("mtime ms", a.st_mtim.tv_nsec / 1000000); R("atime", a.st_atim.tv_sec);
    ts[1].tv_sec = 1000; R("futimens", futimens(fd, ts)); fstat(fd, &a); R("mtime by fd", a.st_mtime); ts[0].tv_nsec = UTIME_OMIT; ts[1].tv_nsec = UTIME_NOW; utimensat(AT_FDCWD, "f", ts, 0); stat("f", &a); T("now", a.st_mtime > 1700000000); R("atime omitted", a.st_atime);
    write(fd, "w", 1); stat("f", &a); T("write moves mtime", a.st_mtime > 1700000000); }
  // Hard links.
  { R("link", link("f", "h")); stat("f", &a); stat("h", &b); T("same inode", a.st_ino == b.st_ino); R("nlink", a.st_nlink);
    int h = open("h", O_WRONLY | O_APPEND); write(h, "Z", 1); close(h); stat("f", &a); R("size seen by other", a.st_size);
    R("link exists", link("f", "h")); R("link a folder", link("d", "dh")); R("link nothing", link("nofile", "nn")); unlink("f"); stat("h", &b); R("nlink after", b.st_nlink); R("still there", access("h", F_OK)); rename("h", "f"); }
  // Holes.
  { int h = open("hole", O_CREAT | O_RDWR | O_TRUNC, 0644); pwrite(h, "x", 1, 100000);
    off_t hole = lseek(h, 0, SEEK_HOLE); T("first hole is 0 or the end", hole == 0 || hole == 100001); R("data from 100000", lseek(h, 100000, SEEK_DATA)); R("hole from 100000", lseek(h, 100000, SEEK_HOLE));
    R("hole at end", lseek(h, 100001, SEEK_HOLE)); R("data past end", lseek(h, 200000, SEEK_DATA)); R("hole negative", lseek(h, -1, SEEK_HOLE)); close(h); }
  return 0;
}
