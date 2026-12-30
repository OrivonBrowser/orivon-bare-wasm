// covers: f:fstat f:rename f:unlink f:renameat f:open
// What an open file is once its name is gone, by unlink and by a rename over it; and a rename of "." and ".." in every spelling.
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void is(const char *what, int fd) {
  struct stat s; int r = fstat(fd, &s);
  printf("%s: %d mode %o links %d\n", what, r, s.st_mode, (int)s.st_nlink);
}
static int made(const char *name, int mode) { int fd = open(name, O_CREAT | O_EXCL | O_RDWR, mode); if (fd < 0) perror(name); return fd; }
static void moved(const char *from, const char *to) {
  errno = 0; int r = rename(from, to);
  printf("rename %s %s: %d %s\n", from, to, r, r == 0 ? "" : errno == EBUSY ? "EBUSY" : errno == ENOENT ? "ENOENT" : errno == ENOTDIR ? "ENOTDIR" : errno == EINVAL ? "EINVAL" : strerror(errno));
}

int main(void) {
  umask(022);
  int a = made("a", 0600), b = made("b", 0711), c;
  is("a", a); unlink("a"); is("a without a name", a);
  fchmod(a, 0640); is("and another mode", a);
  a = made("a", 0600); rename("a", "b"); is("b replaced", b); is("a in its place", a);
  fchmod(b, 0700); is("the one replaced, another mode", b); is("a as it was", a);
  b = made("c", 0755); link("c", "c2"); a = made("d", 0640); rename("d", "c"); is("c with a second name", b); unlink("c2"); is("and with none", b);
  mkdir("e", 0755); b = made("e/x", 0700); a = made("y", 0644); rename("y", "e/x"); is("in a folder", b);
  b = made("g", 0755); c = open("g", O_RDONLY); mkfifo("p", 0644); rename("p", "g"); is("under a pipe", b); is("opened to read", c);
  a = made("plain", 0644); b = made("other", 0644); rename("other", "plain"); is("an ordinary one", a);

  mkdir("cur", 0755); if (chdir("cur") != 0) return 1;
  mkdir("n", 0755); close(made("file", 0644));
  const char *pairs[][2] = {{".", "x"}, {".", "../x"}, {"../cur/.", "../x"}, {"..", "x"}, {"n", "."}, {"n", ".."}, {"file", "."}, {".", "file"}, {"nothing", "."},
    {"nothing/.", "x"}, {"nothing/..", "x"}, {"file/.", "x"}, {"file/..", "x"}, {"n", "nothing/."}, {"n", "file/."}, {"nothing/x", "."}, {"file/x", ".."}, {".", "nothing/x"}, {"../cur", "x"}};
  for (unsigned i = 0; i < sizeof pairs / sizeof *pairs; i++) moved(pairs[i][0], pairs[i][1]);
  moved("../cur", "../moved");
  printf("here still: %d\n", access("file", F_OK));
  return 0;
}
