// build: fork
// covers: f:readlink f:realpath f:open o:O_TRUNC f:symlink
// Names asked about again and again by readlink and realpath while they come, go and become links, and files that are emptied by an open right after they became one.
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static void ask(const char *what, const char *path) {
  char to[PATH_MAX]; struct stat s;
  // Twice, for what is answered from what the first was told.
  for (int i = 0; i < 3; i++) {
    lstat(path, &s); errno = 0;
    ssize_t n = readlink(path, to, sizeof to);
    if (i == 2) printf("%s: %.*s%s\n", what, n < 0 ? 0 : (int)n, to, n < 0 ? errno == EINVAL ? "EINVAL" : errno == ENOENT ? "ENOENT" : errno == ENOTDIR ? "ENOTDIR" : strerror(errno) : "");
  }
}
static void put(const char *path, const char *text, int flags) {
  int fd = open(path, O_WRONLY | flags, 0644); if (fd < 0 || write(fd, text, strlen(text)) < 0) printf("%s: %s\n", path, strerror(errno)); close(fd);
}
static void is(const char *path) { char b[64] = ""; int fd = open(path, O_RDONLY); ssize_t n = read(fd, b, 63); struct stat s; lstat(path, &s); printf("%s: %.*s%s\n", path, n < 0 ? 0 : (int)n, b, S_ISLNK(s.st_mode) ? " (a link)" : ""); close(fd); }

int main(void) {
  char here[PATH_MAX], path[PATH_MAX + 32], real[PATH_MAX]; getcwd(here, sizeof here);
  mkdir("d", 0755); mkdir("d/e", 0755); put("d/f", "abc", O_CREAT);
  snprintf(path, sizeof path, "%s/d/f", here); ask("a file", path);
  snprintf(path, sizeof path, "%s/d/e", here); ask("a folder", path);
  snprintf(path, sizeof path, "%s/d/g", here); ask("nothing", path);
  symlink("f", path); ask("a link now", path);
  unlink(path); ask("nothing again", path);
  unlink("d/f"); symlink("e", "d/f"); snprintf(path, sizeof path, "%s/d/f", here); ask("the file is a link now", path);
  char to; errno = 0; int none = readlink(path, &to, 0); printf("no room: %d %d\n", none, errno == EINVAL);
  snprintf(path, sizeof path, "%s/d/f/../e/.", here);
  for (int i = 0; i < 3; i++) printf("realpath: %s\n", realpath(path, real) ? strrchr(real, 'd') : strerror(errno));
  put("target", "old target", O_CREAT); put("was", "long text of a file", O_CREAT);
  put("was", "file", O_CREAT | O_TRUNC); is("was");
  unlink("was"); symlink("target", "was"); put("was", "through", O_CREAT | O_TRUNC); is("was"); is("target");
  put("target", "", O_TRUNC); put("was", "empty before", O_CREAT | O_TRUNC); is("was"); is("target");
  // A child, a program of its own, makes the link.
  put("other", "text", O_CREAT);
  for (int i = 0; i < 20; i++) {
    char name[16]; sprintf(name, "n%d", i); put(name, "plain", O_CREAT);
    if (fork() == 0) { unlink(name); _exit(symlink("other", name)); }
    int status; wait(&status);
    char text[16]; sprintf(text, "round %d", i); put(name, text, O_CREAT | O_TRUNC);
    char got[16] = ""; int fd = open("other", O_RDONLY); read(fd, got, 15); close(fd);
    if (strcmp(got, text) || readlink(name, real, sizeof real) != 5) printf("round %d wrote elsewhere: %s\n", i, got);
  }
  is("n19"); is("other");
  return 0;
}
