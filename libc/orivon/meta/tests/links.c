// Two names of one file.
// build: eh
// covers: f:link f:linkat f:rename f:stat f:unlink
#include "common.h"

static void show(const char *label, const char *path) {
  struct stat st;
  char text[16] = "";
  if (stat(path, &st)) { printf("%s: %s\n", label, errname(errno)); return; }
  int fd = open(path, O_RDONLY);
  read(fd, text, sizeof text - 1);
  close(fd);
  printf("%s: links %d mode %o %s\n", label, (int)st.st_nlink, (unsigned)st.st_mode & 07777, text);
}

int main(void) {
  umask(022);
  workplace("w");
  int fd = open("a", O_CREAT | O_WRONLY | O_TRUNC, 0644);
  write(fd, "one", 3);
  close(fd);
  chmod("a", 0640);
  printf("link %s\n", err(link("a", "b")));
  struct stat a, b;
  stat("a", &a);
  stat("b", &b);
  printf("same %d\n", a.st_ino == b.st_ino);
  show("b", "b");
  fd = open("b", O_WRONLY | O_APPEND);
  write(fd, " two", 4);
  close(fd);
  show("a", "a");
  chmod("b", 0600);
  show("a", "a");
  printf("rename onto itself %s\n", err(rename("a", "b")));
  show("a", "a");
  show("b", "b");
  printf("exists %s\n", err(link("a", "b")));
  printf("missing %s\n", err(link("none", "c")));
  mkdir("d", 0755);
  printf("folder %s\n", err(link("d", "e")));
  printf("other mount %s\n", err(link("a", "/dev/shm/meta-link")));
  printf("linkat %s\n", err(linkat(AT_FDCWD, "a", AT_FDCWD, "d/c", 0)));
  show("d/c", "d/c");
  printf("unlink %s\n", err(unlink("a")));
  show("b", "b");
  show("a", "a");
  unlink("d/c");
  show("b", "b");
  return 0;
}
