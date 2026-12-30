// What a program does with link(): the move that replaces nothing (git), and the lock taken by linking.
// build: fork
// covers: f:read f:stat f:write
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static void put(const char *path, const char *text) {
  int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0644);
  if (fd < 0 || write(fd, text, strlen(text)) != (ssize_t)strlen(text) || close(fd)) perror(path);
}

static void show(const char *path) {
  struct stat s;
  if (stat(path, &s)) { printf("%s: %s\n", path, errno == ENOENT ? "not there" : strerror(errno)); return; }
  char text[64] = { 0 };
  int fd = open(path, O_RDONLY);
  if (fd < 0 || read(fd, text, sizeof text - 1) < 0) perror(path);
  close(fd);
  printf("%s: links %d, %s\n", path, (int)s.st_nlink, text);
}

static int result(const char *what, int r) {
  printf("%s: %s\n", what, r == 0 ? "done" : errno == EEXIST ? "there already" : errno == ENOENT ? "not there" : strerror(errno));
  return r;
}

int main(void) {
  struct stat a, b;
  mkdir("d", 0755);
  put("d/tmp", "object");
  result("link", link("d/tmp", "d/obj"));
  stat("d/tmp", &a);
  stat("d/obj", &b);
  printf("one file: %d, links %d %d\n", a.st_ino == b.st_ino, (int)a.st_nlink, (int)b.st_nlink);
  result("link again", link("d/tmp", "d/obj"));
  result("unlink", unlink("d/tmp"));
  show("d/tmp");
  show("d/obj");
  stat("d/obj", &b);
  printf("same number: %d\n", a.st_ino == b.st_ino);

  put("d/mine", "one");
  result("link", link("d/mine", "d/lock"));
  result("unlink the new name", unlink("d/lock"));
  show("d/mine");
  show("d/lock");

  result("link", link("d/mine", "d/lock"));
  show("d/lock");
  put("d/new", "two");
  result("rename over the first", rename("d/new", "d/mine"));
  show("d/mine");
  show("d/lock");

  result("link", link("d/mine", "d/child"));
  fflush(stdout);
  pid_t child = fork();
  if (child == 0) {
    put("d/other", "child");
    result("child links the same name", link("d/other", "d/child"));
    fflush(stdout);
    _exit(0);
  }
  waitpid(child, NULL, 0);
  result("exclusive create of it", open("d/child", O_WRONLY | O_CREAT | O_EXCL, 0644) < 0 ? -1 : 0);
  show("d/mine");
  show("d/child");
  result("link into no folder", link("d/mine", "none/x"));
  return 0;
}
