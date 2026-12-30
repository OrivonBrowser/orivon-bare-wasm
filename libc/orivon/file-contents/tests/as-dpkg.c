// How a package manager replaces files: the new one made beside with O_EXCL and synced, the old one kept by a hard link, the new one
// renamed over it, links replaced by rename, the folder synced, the backup removed.
// covers: f:open f:link f:rename f:unlink f:symlink f:readlink f:lstat f:fchown f:utime f:fsync f:readdir o:O_EXCL
#include "t.h"
#include <dirent.h>
#include <utime.h>

static int cmp(const void *a, const void *b) { return strcmp(a, b); }
static void listing(const char *dir) {
  DIR *d = opendir(dir);
  static char n[64][64];
  int k = 0;
  struct dirent *e;
  while ((e = readdir(d))) if (e->d_name[0] != '.') snprintf(n[k++], 64, "%s", e->d_name);
  closedir(d);
  qsort(n, k, 64, cmp);
  printf("%s:", dir);
  for (int i = 0; i < k; i++) printf(" %s", n[i]);
  putchar('\n');
}
static void unpack(const char *name, const char *text) {
  char new[128], tmp[128];
  snprintf(new, sizeof new, "pkg/%s.dpkg-new", name);
  snprintf(tmp, sizeof tmp, "pkg/%s.dpkg-tmp", name);
  char path[128];
  snprintf(path, sizeof path, "pkg/%s", name);
  unlink(new);
  int fd = open(new, O_CREAT | O_EXCL | O_WRONLY, 0);
  if (fd < 0) { printf("open %s\n", en(errno)); return; }
  CK("write", write(fd, text, strlen(text)));
  CK("chown", fchown(fd, getuid(), getgid()));
  CK("chmod", fchmod(fd, 0755));
  CK("fsync", fsync(fd));
  close(fd);
  struct utimbuf t = {100, 200};
  CK("utime", utime(new, &t));
  struct stat s;
  if (!lstat(path, &s)) { unlink(tmp); CK("keep old by link", link(path, tmp)); }
  CK("rename over", rename(new, path));
}

int main(void) {
  mkdir("pkg", 0755);
  put("pkg/tool", "old");
  int running = open("pkg/tool", O_RDONLY);
  unpack("tool", "new version");
  listing("pkg");
  printf("tool %s\n", slurp("pkg/tool"));
  printf("backup %s\n", slurp("pkg/tool.dpkg-tmp"));
  char b[32] = {0};
  CK("the open old one still reads", read(running, b, 10));
  printf("  %s\n", b);
  struct stat s;
  stat("pkg/tool", &s);
  printf("mtime %lld mode-is-file %d\n", (long long)s.st_mtime, S_ISREG(s.st_mode));
  CK("symlink new", symlink("tool", "pkg/alias.dpkg-new"));
  CK("rename link", rename("pkg/alias.dpkg-new", "pkg/alias"));
  CK("replace link", (symlink("other", "pkg/alias.dpkg-new"), rename("pkg/alias.dpkg-new", "pkg/alias")));
  char t[64] = {0};
  CK("readlink", readlink("pkg/alias", t, sizeof t));
  printf("  %s\n", t);
  lstat("pkg/alias", &s);
  printf("still a link %d\n", S_ISLNK(s.st_mode));
  int dir = open("pkg", O_RDONLY | O_DIRECTORY);
  CK("folder fsync", fsync(dir));
  CK("remove backup", unlink("pkg/tool.dpkg-tmp"));
  listing("pkg");
  return 0;
}
