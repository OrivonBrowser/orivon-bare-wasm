// What three programs do with these calls, cut small: tail -F (a watch of a file and its folder across a rotation), SQLite's
// rollback-journal locking (byte ranges at 1 GiB, between two processes), and cp -a (times, mode, links and attributes copied).
// build: fork
#include <dirent.h>
#include <fcntl.h>
#include <poll.h>
#include <sys/inotify.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/xattr.h>
#include <unistd.h>
#include "say.h"

// tail -F
static void tail(void) {
  setvbuf(stdout, 0, _IONBF, 0); // the children print too, and must not carry these lines with them
  mkdir("log", 0755); close(open("log/a", O_CREAT | O_WRONLY, 0644));
  int go[2], did[2]; char x; pipe(go); pipe(did);
  pid_t w = fork();
  if (!w) { // the writer and the rotator
    int fd = open("log/a", O_WRONLY | O_APPEND);
    read(go[0], &x, 1); write(fd, "one\n", 4); write(did[1], "d", 1);
    read(go[0], &x, 1); rename("log/a", "log/a.1"); int n = open("log/a", O_CREAT | O_WRONLY | O_APPEND, 0644); write(fd, "late\n", 5); write(n, "two\n", 4); write(did[1], "d", 1);
    read(go[0], &x, 1); unlink("log/a.1"); close(fd); close(n); write(did[1], "d", 1); _exit(0);
  }
  int in = inotify_init1(IN_NONBLOCK), fd = open("log/a", O_RDONLY);
  int wf = inotify_add_watch(in, "log/a", IN_MODIFY | IN_ATTRIB | IN_DELETE_SELF | IN_MOVE_SELF);
  int wd = inotify_add_watch(in, "log", IN_CREATE | IN_MOVED_TO);
  for (int step = 0; step < 3; step++) {
    write(go[1], "g", 1); read(did[0], &x, 1);
    struct pollfd p = {in, POLLIN, 0}; char b[4096] __attribute__((aligned(8))); int moved = 0, created = 0, modified = 0, gone = 0, ignored = 0;
    while (poll(&p, 1, 500) > 0) { ssize_t n = read(in, b, sizeof b); for (char *q = b; q < b + n;) { struct inotify_event *e = (void *)q; q += sizeof *e + e->len;
      if (e->wd == wf) { modified |= !!(e->mask & IN_MODIFY); moved |= !!(e->mask & IN_MOVE_SELF); gone |= !!(e->mask & IN_DELETE_SELF); ignored |= !!(e->mask & IN_IGNORED); }
      if (e->wd == wd && !strcmp(e->name, "a")) created |= !!(e->mask & IN_CREATE); } }
    char got[64] = {0}; read(fd, got, 63); for (char *c = got; *c; c++) if (*c == '\n') *c = '/';
    printf("tail step %d: modified %d moved %d created %d gone %d ignored %d read '%s'\n", step, modified, moved, created, gone, ignored, got);
    if (created) { close(fd); fd = open("log/a", O_RDONLY); memset(got, 0, 64); read(fd, got, 63); for (char *c = got; *c; c++) if (*c == '\n') *c = '/'; printf("tail reopened: '%s'\n", got); }
  }
  waitpid(w, 0, 0); close(in); close(fd);
}

// SQLite: PENDING at 1 GiB, RESERVED after it, 510 SHARED bytes after that.
#define PENDING 0x40000000
#define RESERVED (PENDING + 1)
#define SHARED (PENDING + 2)
static int lock(int fd, int type, off_t at, off_t len) { struct flock l = {0}; l.l_type = type; l.l_start = at; l.l_len = len; return fcntl(fd, F_SETLK, &l); }
static int shared(int fd) { if (lock(fd, F_RDLCK, PENDING, 1)) return -1; int r = lock(fd, F_RDLCK, SHARED, 510); lock(fd, F_UNLCK, PENDING, 1); return r; }
static void sqlite(void) {
  int fd = open("db", O_CREAT | O_RDWR, 0644); int go[2], did[2]; char x; pipe(go); pipe(did);
  pid_t c = fork();
  if (!c) { int o = open("db", O_RDWR);
    read(go[0], &x, 1); R("reader: shared", shared(o)); R("reader: reserved", lock(o, F_WRLCK, RESERVED, 1)); write(did[1], "d", 1);
    read(go[0], &x, 1); R("reader: new shared while pending", (lock(o, F_UNLCK, SHARED, 510), shared(o))); write(did[1], "d", 1);
    read(go[0], &x, 1); R("reader: shared after commit", shared(o)); write(did[1], "d", 1); _exit(0); }
  R("writer: shared", shared(fd)); R("writer: reserved", lock(fd, F_WRLCK, RESERVED, 1));
  write(go[1], "g", 1); read(did[0], &x, 1);
  R("writer: pending", lock(fd, F_WRLCK, PENDING, 1)); R("writer: exclusive while read", lock(fd, F_WRLCK, SHARED, 510));
  write(go[1], "g", 1); read(did[0], &x, 1);
  R("writer: exclusive", lock(fd, F_WRLCK, SHARED, 510));
  R("writer: release", lock(fd, F_UNLCK, PENDING, 512));
  write(go[1], "g", 1); read(did[0], &x, 1); waitpid(c, 0, 0);
  R("size stays", lseek(fd, 0, SEEK_END)); close(fd);
}

// cp -a
static void copy(const char *from, const char *to) {
  struct stat s; lstat(from, &s);
  if (S_ISLNK(s.st_mode)) { char t[256] = {0}; readlink(from, t, 255); symlink(t, to); }
  else if (S_ISDIR(s.st_mode)) { mkdir(to, 0700); DIR *d = opendir(from); struct dirent *e; while ((e = readdir(d))) { if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue; char a[600], b[600]; snprintf(a, 600, "%s/%s", from, e->d_name); snprintf(b, 600, "%s/%s", to, e->d_name); copy(a, b); } closedir(d); chmod(to, s.st_mode & 07777); }
  else { int i = open(from, O_RDONLY), o = open(to, O_CREAT | O_EXCL | O_WRONLY, 0600); char b[4096]; ssize_t n; while ((n = read(i, b, sizeof b)) > 0) write(o, b, n);
    char names[512], v[256]; ssize_t l = flistxattr(i, names, sizeof names); for (char *p = names; p < names + l; p += strlen(p) + 1) { ssize_t k = fgetxattr(i, p, v, sizeof v); if (k >= 0 && fsetxattr(o, p, v, k, 0)) printf("fsetxattr: %s\n", en(errno)); }
    fchmod(o, s.st_mode & 07777); struct timespec t[2] = {s.st_atim, s.st_mtim}; futimens(o, t); close(i); close(o); return; }
  struct timespec t[2] = {s.st_atim, s.st_mtim}; utimensat(AT_FDCWD, to, t, AT_SYMLINK_NOFOLLOW);
}
static void cp(void) {
  mkdir("src", 0750); mkdir("src/sub", 0755); int f = open("src/sub/tool", O_CREAT | O_WRONLY, 0755); write(f, "#!/bin/sh\n", 10); close(f);
  setxattr("src/sub/tool", "user.origin", "here", 4, 0); symlink("sub/tool", "src/link");
  struct timespec t[2] = {{1000, 500}, {2000, 123456789}}; utimensat(AT_FDCWD, "src/sub/tool", t, 0); utimensat(AT_FDCWD, "src/link", t, AT_SYMLINK_NOFOLLOW); utimensat(AT_FDCWD, "src/sub", t, 0); utimensat(AT_FDCWD, "src", t, 0);
  copy("src", "dst");
  const char *names[] = {"dst", "dst/sub", "dst/sub/tool", "dst/link"};
  for (int i = 0; i < 4; i++) { struct stat s; lstat(names[i], &s); printf("%s: type %o mode %o mtime %lld.%09ld\n", names[i], s.st_mode & S_IFMT, s.st_mode & 07777, (long long)s.st_mtim.tv_sec, s.st_mtim.tv_nsec); }
  char v[16] = {0}; R("attribute", getxattr("dst/link", "user.origin", v, 15)); printf("value %s\n", v);
}
int main(void) { tail(); sqlite(); cp(); return 0; }
