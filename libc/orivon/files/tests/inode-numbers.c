// A file that is made again under a name has another number while the first is still held, as asyncio asks of a socket
// file before it removes it; a file that stays keeps its number through renames and visits.
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

static unsigned long long number(const char *path) {
  struct stat s;
  return stat(path, &s) ? 0 : (unsigned long long)s.st_ino;
}
static unsigned long long held(int fd) {
  struct stat s;
  return fstat(fd, &s) ? 0 : (unsigned long long)s.st_ino;
}
static int make(const char *path) { return open(path, O_CREAT | O_EXCL | O_RDWR, 0644); }
static int listener(const char *path) {
  struct sockaddr_un a = { .sun_family = AF_UNIX };
  strcpy(a.sun_path, path);
  int s = socket(AF_UNIX, SOCK_STREAM, 0);
  return bind(s, (struct sockaddr *)&a, sizeof a) || listen(s, 1) ? -1 : s;
}

int main(void) {
  int f = make("a");
  unsigned long long first = number("a");
  printf("stays %d %d\n", number("a") == first, held(f) == first);
  unlink("a");
  int g = make("a");
  printf("remade %d old %d new %d\n", number("a") != first, held(f) == first, held(g) == number("a"));

  unsigned long long second = number("a");
  rename("a", "b");
  printf("renamed %d %d\n", number("b") == second, held(g) == second);
  int h = make("a");
  printf("after rename %d still %d\n", number("a") != second, number("b") == second);

  unsigned long long third = number("a");
  rename("a", "b");
  printf("over %d %d\n", number("b") == third, held(g) == second);
  int i = make("a");
  printf("tmp again %d\n", number("a") != number("b"));

  int s = listener("sock");
  unsigned long long bound = number("sock");
  unlink("sock");
  int t = listener("sock");
  printf("socket %d %d %d\n", s >= 0, t >= 0, number("sock") != bound);

  mkdir("d", 0755);
  int d = open("d", O_RDONLY | O_DIRECTORY);
  unsigned long long folder = number("d");
  rename("d", "e");
  printf("folder renamed %d\n", number("e") == folder);
  rmdir("e");
  mkdir("e", 0755);
  printf("folder remade %d\n", number("e") != folder);
  close(f), close(g), close(h), close(i), close(s), close(t), close(d);
  return 0;
}
