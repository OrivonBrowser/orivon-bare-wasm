// build: fork
// covers: p:/proc/self/fd/0 f:open f:fstat f:lseek
// Opening /proc/self/fd/N, /dev/fd/N or /dev/stdin of a file opens it anew: a position, an access and flags of its own, by whatever name it has now.
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static const char *name(int e) { return e == EACCES ? "EACCES" : e == EBADF ? "EBADF" : e == EEXIST ? "EEXIST" : e == ENOENT ? "ENOENT" : e == ENOTDIR ? "ENOTDIR" : e == ELOOP ? "ELOOP" : e ? strerror(e) : "none"; }
static char *of(const char *way, int fd) { static char p[4][64]; static int i; char *s = p[i++ & 3]; sprintf(s, way, fd); return s; }
static void shows(const char *what, int fd) {
  char b[64] = "";
  errno = 0;
  int n = read(fd, b, sizeof b - 1);
  printf("%s: %d \"%s\" %s\n", what, n, n > 0 ? b : "", name(errno));
}
static void refused(const char *what, int fd) { int e = errno; printf("%s: %d %s\n", what, fd < 0, name(e)); }
static void at(const char *what, int fd) { printf("%s at %ld\n", what, (long)lseek(fd, 0, SEEK_CUR)); }
static void fill(const char *path, const char *text) { int f = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644); write(f, text, strlen(text)); close(f); }

int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  const char *ways[] = { "/proc/self/fd/%d", "/dev/fd/%d" };
  for (int w = 0; w < 2; w++) {
    printf("-- %s\n", ways[w]);
    fill("f", "0123456789");
    int fd = open("f", O_RDONLY), again;
    char b[16] = "";
    read(fd, b, 4);
    again = open(of(ways[w], fd), O_RDONLY);
    at("the new one", again); at("the first", fd);
    shows("read of the new one", again);
    at("the first", fd);
    shows("read of the first", fd);
    int wr = open(of(ways[w], fd), O_WRONLY);
    printf("a writer from a reader: %ld\n", (long)write(wr, "AB", 2));
    shows("read of the writer", wr);
    int ap = open(of(ways[w], fd), O_WRONLY | O_APPEND);
    printf("an appender: %ld, flag %d, the first's %d\n", (long)write(ap, "xy", 2), !!(fcntl(ap, F_GETFL) & O_APPEND), !!(fcntl(fd, F_GETFL) & O_APPEND));
    lseek(fd, 0, SEEK_SET); shows("what is in it", fd);
    int cut = open(of(ways[w], fd), O_RDWR | O_TRUNC);
    struct stat st, on;
    fstat(fd, &st); fstat(cut, &on);
    printf("O_TRUNC leaves %ld, the same file %d\n", (long)st.st_size, st.st_ino == on.st_ino);
    refused("O_CREAT|O_EXCL", open(of(ways[w], fd), O_RDWR | O_CREAT | O_EXCL, 0600));
    refused("O_DIRECTORY", open(of(ways[w], fd), O_RDONLY | O_DIRECTORY));
    refused("closed", open(of(ways[w], 77), O_RDONLY));
    write(cut, "after", 5);
    rename("f", "g"); fill("f", "another");
    shows("once renamed, by its number", open(of(ways[w], fd), O_RDONLY));
    int both = open("g", O_RDWR);
    unlink("g");
    int kept = open(of(ways[w], both), O_RDWR);
    at("once removed", kept);
    shows("  its bytes", kept);
    write(kept, "+", 1);
    close(both); close(cut); close(wr); close(ap); close(again);
    lseek(kept, 0, SEEK_SET); shows("  with the first one closed", kept);
    fstat(kept, &st); printf("  names %d, size %ld\n", (int)st.st_nlink, (long)st.st_size);
    int last = open(of(ways[w], kept), O_RDWR | O_TRUNC);
    fstat(kept, &st); printf("  emptied by O_TRUNC: %d %ld\n", last >= 0, (long)st.st_size);
    close(last); close(kept); close(fd);
  }
  printf("-- standard input\n");
  fill("in", "one\ntwo\n");
  int in = open("in", O_RDONLY);
  dup2(in, 0); close(in);
  char c[5] = ""; read(0, c, 4);
  shows("/dev/stdin", open("/dev/stdin", O_RDONLY));
  at("the one it had", 0);
  if (fork() == 0) { shows("a child, by its parent's number", open(of("/proc/%d/fd/0", getppid()), O_RDONLY)); fflush(stdout); _exit(0); }
  wait(0);
  printf("-- a pipe is the same pipe\n");
  int p[2]; pipe(p);
  write(p[1], "hello", 5);
  shows("its reading end again", open(of("/proc/self/fd/%d", p[0]), O_RDONLY));
  int w2 = open(of("/proc/self/fd/%d", p[1]), O_WRONLY);
  close(p[1]);
  printf("a second writer: %ld\n", (long)write(w2, "more", 4));
  shows("read", p[0]);
  close(w2);
  shows("and its end", p[0]);
  return 0;
}
