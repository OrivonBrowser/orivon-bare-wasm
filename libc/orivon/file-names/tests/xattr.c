// Extended attributes on a file, a folder, a link and a descriptor, with the manual's errors and limits.
// covers: f:getxattr f:lgetxattr f:fgetxattr f:setxattr f:lsetxattr f:fsetxattr f:listxattr f:llistxattr f:flistxattr f:removexattr f:lremovexattr f:fremovexattr
#include <fcntl.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <unistd.h>
#include "say.h"
static char names[70000];
static void list(const char *label, ssize_t n) {
  if (n < 0) { printf("%s: -1 %s\n", label, en(errno)); return; }
  // Only our own names, sorted: a system may add its own.
  char *own[64]; int c = 0;
  for (char *p = names; p < names + n; p += strlen(p) + 1) if (!strncmp(p, "user.", 5) && c < 64) own[c++] = p;
  for (int i = 0; i < c; i++) for (int j = i + 1; j < c; j++) if (strcmp(own[i], own[j]) > 0) { char *t = own[i]; own[i] = own[j]; own[j] = t; }
  printf("%s:", label); for (int i = 0; i < c; i++) printf(" %s", own[i]); printf("\n");
}
int main(void) {
  char v[256];
  close(open("f", O_CREAT | O_WRONLY, 0644)); mkdir("d", 0755); symlink("f", "l"); symlink("nowhere", "dangling");
  R("get absent", getxattr("f", "user.a", v, sizeof v));
  R("set", setxattr("f", "user.a", "hello", 5, 0));
  R("set create again", setxattr("f", "user.a", "x", 1, XATTR_CREATE));
  R("set replace absent", setxattr("f", "user.b", "x", 1, XATTR_REPLACE));
  R("set create", setxattr("f", "user.b", "", 0, XATTR_CREATE));
  R("size query", getxattr("f", "user.a", NULL, 0));
  R("get", getxattr("f", "user.a", v, sizeof v)); printf("value: %.5s\n", v);
  R("get small", getxattr("f", "user.a", v, 3));
  R("get exact", getxattr("f", "user.a", v, 5));
  R("get empty", getxattr("f", "user.b", v, sizeof v));
  R("replace longer", setxattr("f", "user.a", "0123456789", 10, XATTR_REPLACE));
  R("get longer", getxattr("f", "user.a", v, sizeof v)); printf("value: %.10s\n", v);
  R("set binary", setxattr("f", "user.bin", "a\0b\0\xff", 5, 0));
  R("get binary", getxattr("f", "user.bin", v, sizeof v)); T("binary same", !memcmp(v, "a\0b\0\xff", 5));
  R("set both flags", setxattr("f", "user.c", "x", 1, XATTR_CREATE | XATTR_REPLACE));
  R("set bad flags", setxattr("f", "user.c", "x", 1, 8));
  R("set no namespace", setxattr("f", "plain", "x", 1, 0));
  R("set empty name", setxattr("f", "", "x", 1, 0));
  R("set bare user.", setxattr("f", "user.", "x", 1, 0));
  { char n[300]; strcpy(n, "user."); memset(n + 5, 'n', 250); n[255] = 0; R("set name 255", setxattr("f", n, "x", 1, 0)); R("get name 255", getxattr("f", n, v, sizeof v)); R("remove name 255", removexattr("f", n));
    memset(n + 5, 'n', 251); n[256] = 0; R("set name 256", setxattr("f", n, "x", 1, 0)); R("get name 256", getxattr("f", n, v, sizeof v)); }
  { char *big = calloc(1, 70000); R("set value 65537", setxattr("f", "user.big", big, 65537, 0)); }
  R("set no file", setxattr("nofile", "user.a", "x", 1, 0));
  R("get no file", getxattr("nofile", "user.a", v, sizeof v));
  R("list no file", listxattr("nofile", names, sizeof names));
  R("remove no file", removexattr("nofile", "user.a"));
  R("set empty path", setxattr("", "user.a", "x", 1, 0));
  R("set through a file", setxattr("f/x", "user.a", "x", 1, 0));
  list("list", listxattr("f", names, sizeof names));
  R("list size", listxattr("f", NULL, 0));
  R("list small", listxattr("f", names, 3));
  R("remove", removexattr("f", "user.bin"));
  R("remove again", removexattr("f", "user.bin"));
  list("list after", listxattr("f", names, sizeof names));
  // Links: the plain calls follow, the l calls do not, and user.* is not allowed on a link itself.
  R("get via link", getxattr("l", "user.a", v, sizeof v));
  R("set via link", setxattr("l", "user.vialink", "1", 1, 0));
  R("target has it", getxattr("f", "user.vialink", v, sizeof v));
  R("lget on link", lgetxattr("l", "user.a", v, sizeof v));
  R("lset on link", lsetxattr("l", "user.a", "z", 1, 0));
  R("lremove on link", lremovexattr("l", "user.a"));
  list("llist link", llistxattr("l", names, sizeof names));
  R("lget file", lgetxattr("f", "user.a", v, sizeof v));
  R("lset file", lsetxattr("f", "user.l", "q", 1, 0));
  list("llist file", llistxattr("f", names, sizeof names));
  R("lremove file", lremovexattr("f", "user.l"));
  R("get dangling", getxattr("dangling", "user.a", v, sizeof v));
  R("set folder", setxattr("d", "user.dir", "D", 1, 0));
  R("get folder", getxattr("d", "user.dir", v, sizeof v));
  list("list folder", listxattr("d", names, sizeof names));
  int fd = open("f", O_RDONLY);
  R("fset on read only fd", fsetxattr(fd, "user.fd", "abc", 3, 0));
  R("fset create again", fsetxattr(fd, "user.fd", "abc", 3, XATTR_CREATE));
  R("fset replace absent", fsetxattr(fd, "user.no", "abc", 3, XATTR_REPLACE));
  R("fget", fgetxattr(fd, "user.fd", v, sizeof v)); printf("value: %.3s\n", v);
  R("fget size", fgetxattr(fd, "user.fd", NULL, 0));
  R("fget small", fgetxattr(fd, "user.fd", v, 1));
  list("flist", flistxattr(fd, names, sizeof names));
  R("fremove", fremovexattr(fd, "user.fd"));
  R("fremove again", fremovexattr(fd, "user.fd"));
  R("fget closed", fgetxattr(99, "user.a", v, sizeof v));
  R("fset closed", fsetxattr(99, "user.a", "x", 1, 0));
  R("flist closed", flistxattr(99, names, sizeof names));
  R("fremove closed", fremovexattr(99, "user.a"));
  // What goes with the file: a rename, a second name, an open descriptor after the name is gone; not a new file of the same name.
  rename("f", "g"); R("after rename", getxattr("g", "user.a", v, sizeof v));
  link("g", "h"); R("through hard link", getxattr("h", "user.a", v, sizeof v));
  R("set by one name", setxattr("h", "user.h", "h", 1, 0)); R("read by other", getxattr("g", "user.h", v, sizeof v));
  unlink("g"); unlink("h"); R("open after unlink", fgetxattr(fd, "user.a", v, sizeof v));
  close(open("g", O_CREAT | O_WRONLY, 0644)); R("new file has none", getxattr("g", "user.a", v, sizeof v));
  // Written data and truncation leave attributes alone.
  setxattr("g", "user.k", "kept", 4, 0); int w = open("g", O_WRONLY | O_TRUNC); write(w, "zz", 2); close(w);
  R("after truncate", getxattr("g", "user.k", v, sizeof v));
  // Renaming another file over it takes the other file's attributes.
  close(open("o", O_CREAT | O_WRONLY, 0644)); setxattr("o", "user.o", "o", 1, 0); rename("o", "g");
  R("over: old gone", getxattr("g", "user.k", v, sizeof v)); R("over: new there", getxattr("g", "user.o", v, sizeof v));
  rename("d", "e"); R("folder after rename", getxattr("e", "user.dir", v, sizeof v));
  return 0;
}
