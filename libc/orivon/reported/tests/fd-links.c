// covers: p:/proc/self/fd/0 f:lstat f:readlinkat
// The links of /proc/self/fd say how each descriptor is open and what it is open on; one opened with O_PATH only names a file, which its link opens.
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/stat.h>
#include <unistd.h>

static char here[PATH_MAX];
static const char *at(int fd) { static char p[64]; sprintf(p, "/proc/self/fd/%d", fd); return p; }
/* The working folder and the process's number are another on each computer. */
static const char *plain(char *text) {
  static char out[PATH_MAX];
  char mine[32];
  int n = sprintf(mine, "/proc/%d/", (int)getpid());
  if (!strncmp(text, mine, n)) { sprintf(out, "/proc/PID/%s", text + n); return out; }
  return strncmp(text, here, strlen(here)) || strncmp(text + strlen(here), "/", 1) || !strncmp(text, "/proc", 5) || !strncmp(text, "/dev", 4) ? text : text + strlen(here) + 1;
}
static void link_of(const char *what, const char *path) {
  struct stat st = {0};
  char to[PATH_MAX] = "";
  int r = lstat(path, &st), n = readlink(path, to, sizeof to - 1);
  printf("%s: %d link %d mode %o size %ld, %s\n", what, r, S_ISLNK(st.st_mode), (int)(st.st_mode & 0777), (long)st.st_size, n < 0 ? strerror(errno) : plain(to));
}

int main(void) {
  char b[64] = "";
  getcwd(here, sizeof here);
  if (!here[1]) *here = 0;
  int made = open("file", O_CREAT | O_RDWR, 0644);
  write(made, "bytes", 5);
  mkdir("folder", 0755);
  symlink("file", "link");
  link_of("open to be read", at(open("file", O_RDONLY)));
  link_of("to be written", at(open("file", O_WRONLY)));
  link_of("both", at(made));
  link_of("a folder", at(open("folder", O_RDONLY | O_DIRECTORY)));
  link_of("/dev/null", at(open("/dev/null", O_RDWR)));
  link_of("an eventfd", at(eventfd(0, 0)));
  link_of("an epoll instance", at(epoll_create1(0)));
  link_of("a file of /proc", at(open("/proc/self/status", O_RDONLY)));
  int path = open("file", O_PATH), folder = open("folder", O_PATH), itself = open("link", O_PATH | O_NOFOLLOW);
  link_of("O_PATH", at(path));
  link_of("O_PATH of a folder", at(folder));
  link_of("O_PATH of a link", at(itself));
  struct stat st;
  lstat("/proc/self/exe", &st); printf("exe: size %ld mode %o\n", (long)st.st_size, (int)(st.st_mode & 0777));
  lstat("/proc/self/cwd", &st); printf("cwd: size %ld mode %o\n", (long)st.st_size, (int)(st.st_mode & 0777));
  lstat("/proc/self", &st); printf("self: size %ld mode %o\n", (long)st.st_size, (int)(st.st_mode & 0777));

  printf("read of O_PATH itself: %d", (int)read(path, b, 9)); printf(" %s\n", errno == EBADF ? "EBADF" : "other");
  int fd = open(at(path), O_RDWR);
  int n = read(fd, b, 9);
  printf("opened by its link: %d %.*s, written %d\n", n, n < 0 ? 0 : n, b, (int)write(fd, "+", 1));
  rename("file", "moved");
  link_of("O_PATH once it is renamed", at(path));
  fd = open(at(path), O_RDONLY);
  n = read(fd, b, 9);
  printf("opened by it: %d %.*s\n", n, n < 0 ? 0 : n, b);
  fd = open(at(itself), O_RDONLY);
  printf("O_PATH of a link, opened: %s\n", fd >= 0 ? "done" : errno == ELOOP ? "ELOOP" : strerror(errno));
  n = readlinkat(itself, "", b, sizeof b);
  printf("and read: %.*s\n", n < 0 ? 0 : n, b);
  fd = open(at(folder), O_RDONLY | O_DIRECTORY);
  printf("a folder opened by its link: %d\n", fd >= 0 && openat(fd, "x", O_CREAT | O_WRONLY, 0600) >= 0 && access("folder/x", F_OK) == 0);
  return 0;
}
