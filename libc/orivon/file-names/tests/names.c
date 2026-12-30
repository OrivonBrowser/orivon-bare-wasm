// stat, times, links, folder listing and folder removal, the parts Linux agrees with.
// covers: w:fd_filestat_get w:path_filestat_get w:fd_filestat_set_times w:path_filestat_set_times w:fd_readdir w:path_link w:path_readlink w:path_symlink w:path_remove_directory
#include <dirent.h>
#include <fcntl.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>
#include <utime.h>
#include "say.h"
static int cmp(const void *a, const void *b) { return strcmp(a, b); }
static void ls(const char *p) {
  static char n[512][32]; int c = 0; DIR *d = opendir(p); if (!d) { printf("ls %s: %s\n", p, en(errno)); return; }
  struct dirent *e; while ((e = readdir(d)) && c < 512) snprintf(n[c++], 32, "%.20s%s", e->d_name, e->d_type == DT_DIR ? "/" : e->d_type == DT_LNK ? "@" : "");
  closedir(d); qsort(n, c, 32, cmp); printf("ls %s:", p); for (int i = 0; i < c; i++) printf(" %s", n[i]); printf("\n");
}
int main(void) {
  struct stat s; char x[512] = {0};
  mkdir("w", 0755); chdir("w");
  int fd = open("f", O_CREAT | O_RDWR, 0644); write(fd, "abc", 3);
  ls("."); mkdir("d", 0755); symlink("f", "l"); link("f", "h"); ls(".");
  R("stat", stat("f", &s)); R("size", s.st_size); T("regular", S_ISREG(s.st_mode)); R("nlink", s.st_nlink); T("mtime recent", s.st_mtime > 1700000000); T("atime recent", s.st_atime > 1700000000); T("ctime recent", s.st_ctime > 1700000000);
  R("fstat", fstat(fd, &s)); R("size", s.st_size); R("fstat closed", fstat(99, &s)); R("stat no file", stat("no", &s)); R("stat through file", stat("f/x", &s)); R("stat empty", stat("", &s));
  R("lstat", lstat("l", &s)); T("is link", S_ISLNK(s.st_mode)); R("size", s.st_size); fstat(0, &s); R("fstatat nofollow", fstatat(AT_FDCWD, "l", &s, AT_SYMLINK_NOFOLLOW)); T("is link", S_ISLNK(s.st_mode)); R("fstatat bad flag", fstatat(AT_FDCWD, "l", &s, 0x40000));
  { struct timespec t[2] = {{100, 5}, {200, 6000000}}; R("utimensat", utimensat(AT_FDCWD, "f", t, 0)); stat("f", &s); R("atime", s.st_atime); R("mtime", s.st_mtime); R("mtime ns", s.st_mtim.tv_nsec);
    R("by hard link", stat("h", &s)); R("mtime", s.st_mtime);
    t[1].tv_sec = 300; R("through link", utimensat(AT_FDCWD, "l", t, 0)); stat("f", &s); R("target mtime", s.st_mtime); t[1].tv_sec = 400; R("of the link", utimensat(AT_FDCWD, "l", t, AT_SYMLINK_NOFOLLOW)); lstat("l", &s); R("link mtime", s.st_mtime); stat("f", &s); R("target kept", s.st_mtime);
    t[1].tv_nsec = 2000000000; R("bad nsec", utimensat(AT_FDCWD, "f", t, 0)); R("no file", utimensat(AT_FDCWD, "no", NULL, 0)); R("null times", utimensat(AT_FDCWD, "f", NULL, 0)); stat("f", &s); T("now", s.st_mtime > 1700000000 && s.st_atime > 1700000000);
    t[1].tv_nsec = 0; t[1].tv_sec = 500; R("futimens", futimens(fd, t)); fstat(fd, &s); R("mtime", s.st_mtime); R("futimens closed", futimens(99, t));
    struct utimbuf u = {600, 700}; R("utime", utime("f", &u)); stat("f", &s); R("mtime", s.st_mtime);
    struct timeval v[2] = {{800, 0}, {900, 500000}}; R("utimes", utimes("f", v)); stat("f", &s); R("mtime", s.st_mtime); R("mtime ns", s.st_mtim.tv_nsec);
    v[1].tv_sec = -5; R("before 1970", utimes("f", v)); stat("f", &s); R("mtime", s.st_mtime);
    v[1].tv_sec = 5000000000LL; R("after 2106", utimes("f", v)); stat("f", &s); R("mtime", s.st_mtime);
    stat("d", &s); t[1].tv_sec = 1234; R("folder times", utimensat(AT_FDCWD, "d", t, 0)); stat("d", &s); R("folder mtime", s.st_mtime); close(open("d/new", O_CREAT | O_WRONLY, 0644)); stat("d", &s); T("folder moves with a new entry", s.st_mtime > 1700000000); t[1].tv_sec = 1234; utimensat(AT_FDCWD, "d", t, 0); unlink("d/new"); stat("d", &s); T("and with a removal", s.st_mtime > 1700000000); }
  R("readlink", readlink("l", x, sizeof x)); printf("to %.1s\n", x); memset(x, 0, 9); R("readlink short", readlink("./h", x, 1)); symlink("abcdefgh", "long"); R("truncated", readlink("long", x, 3)); printf("to %s\n", x); R("readlink zero", readlink("long", x, 0)); R("readlink file", readlink("f", x, 9)); R("readlink no", readlink("no", x, 9)); R("readlink dir", readlink("d", x, 9));
  R("symlink exists", symlink("x", "f")); R("symlink empty target", symlink("", "e1")); R("symlink empty name", symlink("x", "")); R("symlink no parent", symlink("x", "no/l"));
  { char far[300]; memset(far, 'a', 299); far[299] = 0; R("long target", symlink(far, "far")); memset(x, 0, sizeof x); R("read it", readlink("far", x, sizeof x)); R("open through long name", open("far", O_RDONLY)); }
  R("linkat of link itself", linkat(AT_FDCWD, "l", AT_FDCWD, "hl", 0)); lstat("hl", &s); T("linked the link", S_ISLNK(s.st_mode)); R("linkat follow", linkat(AT_FDCWD, "l", AT_FDCWD, "hf", AT_SYMLINK_FOLLOW)); lstat("hf", &s); T("linked the file", S_ISREG(s.st_mode)); R("link no parent", link("f", "no/h"));
  unlink("e1");
  R("rmdir full", (close(open("d/k", O_CREAT | O_WRONLY, 0644)), rmdir("d"))); unlink("d/k"); R("rmdir", rmdir("d")); R("rmdir again", rmdir("d")); R("rmdir link to folder", (mkdir("r", 0755), symlink("r", "rl"), rmdir("rl"))); R("rmdir slash", rmdir("r/")); R("rmdir dotdot", rmdir("..")); R("rmdir empty", rmdir(""));
  ls(".");
  // Many entries, read with rewinddir, telldir and seekdir.
  mkdir("m", 0755); for (int i = 0; i < 700; i++) { char n[32]; snprintf(n, 32, "m/e%03d", i); close(open(n, O_CREAT | O_WRONLY, 0644)); }
  { DIR *d = opendir("m"); struct dirent *e; int c = 0; long mark = 0; char at[32] = ""; while ((e = readdir(d))) { c++; if (c == 350) mark = telldir(d); else if (c == 351) strcpy(at, e->d_name); } R("entries", c); seekdir(d, mark); e = readdir(d); T("seekdir returns there", e && !strcmp(e->d_name, at)); rewinddir(d); c = 0; while (readdir(d)) c++; R("again", c);
    rewinddir(d); c = 0; while ((e = readdir(d))) { if (e->d_name[0] == 'e') { char n[300]; snprintf(n, sizeof n, "m/%s", e->d_name); c += !unlink(n); } } R("removed while reading", c); closedir(d); R("rmdir", rmdir("m")); }
  R("opendir file", opendir("f") != NULL); R("opendir no", opendir("no") != NULL);
  chdir(".."); ls("w");
  return 0;
}
