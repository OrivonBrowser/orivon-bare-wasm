// Extended attributes, as ext4 answers an ordinary user.
// build: eh
// covers: f:fgetxattr f:flistxattr f:fremovexattr f:fsetxattr f:getxattr f:lgetxattr f:listxattr f:llistxattr f:lsetxattr f:removexattr f:setxattr
#include "common.h"
#include <sys/xattr.h>

static void get(const char *path, const char *name) {
  char value[64];
  ssize_t n = getxattr(path, name, value, sizeof value);
  if (n < 0) printf("get %s: %s\n", name, errname(errno));
  else printf("get %s: %.*s\n", name, (int)n, value);
}

static void list(const char *path) {
  char names[256];
  ssize_t n = listxattr(path, names, sizeof names);
  int count = 0, one = 0, two = 0;
  for (ssize_t at = 0; at < n; at += strlen(names + at) + 1) {
    count++;
    one |= !strcmp(names + at, "user.one");
    two |= !strcmp(names + at, "user.two");
  }
  printf("list %d: %d one=%d two=%d\n", (int)n, count, one, two);
}

int main(void) {
  umask(022);
  workplace("w");
  unlink("f");
  close(open("f", O_CREAT | O_WRONLY, 0644));
  list("f");
  get("f", "user.one");
  printf("set %s %s\n", err(setxattr("f", "user.one", "first", 5, 0)), err(setxattr("f", "user.two", "", 0, XATTR_CREATE)));
  get("f", "user.one");
  get("f", "user.two");
  list("f");
  printf("size %d list %d\n", (int)getxattr("f", "user.one", 0, 0), (int)listxattr("f", 0, 0));
  char small[2];
  printf("short %s %s\n", err(getxattr("f", "user.one", small, 2)), err(listxattr("f", small, 2)));
  printf("create %s replace %s\n", err(setxattr("f", "user.one", "x", 1, XATTR_CREATE)), err(setxattr("f", "user.no", "x", 1, XATTR_REPLACE)));
  printf("flags %s\n", err(setxattr("f", "user.one", "x", 1, 16)));
  printf("replace %s\n", err(setxattr("f", "user.one", "second", 6, XATTR_REPLACE)));
  get("f", "user.one");
  static char big[70000];
  printf("too big %s %s\n", err(setxattr("f", "user.big", big, 70000, 0)), err(setxattr("f", "user.big", big, 8000, 0)));
  char long_name[300];
  memset(long_name, 'n', sizeof long_name - 1);
  memcpy(long_name, "user.", 5);
  long_name[299] = 0;
  printf("names %s %s %s\n", err(setxattr("f", long_name, "x", 1, 0)), err(setxattr("f", "user.", "x", 1, 0)), err(setxattr("f", "plain", "x", 1, 0)));
  printf("trusted %s ", err(setxattr("f", "trusted.a", "x", 1, 0)));
  get("f", "trusted.a");
  printf("security %s ", err(setxattr("f", "security.other", "x", 1, 0)));
  get("f", "security.other");
  rename("f", "g");
  get("g", "user.one");
  int fd = open("g", O_RDONLY);
  char value[16];
  printf("fget %d\n", (int)fgetxattr(fd, "user.one", value, sizeof value));
  printf("fset %s\n", err(fsetxattr(fd, "user.fd", "y", 1, 0)));
  const char *gone = err(fremovexattr(fd, "user.fd"));
  printf("fremove %s %s\n", gone, err(fremovexattr(fd, "user.fd")));
  printf("flist %d\n", (int)flistxattr(fd, 0, 0));
  close(fd);
  chmod("g", 0444);
  printf("read-only file %s ", err(setxattr("g", "user.one", "x", 1, 0)));
  get("g", "user.one");
  chmod("g", 0200);
  printf("write-only file ");
  get("g", "user.one");
  chmod("g", 0644);
  gone = err(removexattr("g", "user.one"));
  printf("remove %s %s\n", gone, err(removexattr("g", "user.one")));
  printf("missing %s\n", err(setxattr("none", "user.a", "x", 1, 0)));
  symlink("g", "l");
  printf("on a link %s %d\n", err(lsetxattr("l", "user.a", "x", 1, 0)), (int)llistxattr("l", 0, 0));
  printf("lget %s\n", err(lgetxattr("l", "user.a", value, sizeof value)));
  mkdir("d", 0755);
  printf("folder %s ", err(setxattr("d", "user.one", "dir", 3, 0)));
  get("d", "user.one");
  unlink("g");
  close(open("g", O_CREAT | O_WRONLY, 0644));
  list("g");
  close(open("/dev/shm/meta-xattr", O_CREAT | O_WRONLY | O_TRUNC, 0600));
  printf("shm %s ", err(setxattr("/dev/shm/meta-xattr", "user.one", "mem", 3, 0)));
  get("/dev/shm/meta-xattr", "user.one");
  unlink("/dev/shm/meta-xattr");
  printf("null %s\n", err(setxattr("/dev/null", "user.one", "x", 1, 0)));
  return 0;
}
