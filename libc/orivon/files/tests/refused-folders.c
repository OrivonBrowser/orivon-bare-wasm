// build: fork
// What Linux refuses to do with a folder: remove it by a name that ends in ".", or open it as a file to be made; and an
// F_DUPFD that asks for a number past the limit.
// covers: f:dup2 f:fcntl f:fork f:open f:rmdir f:setrlimit f:unlinkat
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static const char *name(int number) {
  switch (number) {
    case EINVAL: return "EINVAL";
    case ENOTDIR: return "ENOTDIR";
    case ENOENT: return "ENOENT";
    case EISDIR: return "EISDIR";
    case EEXIST: return "EEXIST";
    case EMFILE: return "EMFILE";
    case EBADF: return "EBADF";
    case EBUSY: return "EBUSY";
    case ENOTEMPTY: return "ENOTEMPTY";
  }
  return strerror(number);
}
static void say(const char *what, int result) { printf("%s %s\n", what, result < 0 ? name(errno) : "ok"); }

int main(int argc, char **argv) {
  if (argc > 1) { say("after exec F_DUPFD 40", fcntl(1, F_DUPFD, 40)); return 0; }
  setvbuf(stdout, 0, _IONBF, 0);
  mkdir("d", 0755);
  close(open("f", O_CREAT | O_WRONLY, 0644));
  say("rmdir .", rmdir("."));
  say("rmdir d/.", rmdir("d/."));
  say("rmdir d/./", rmdir("d/./"));
  say("rmdir f/.", rmdir("f/."));
  say("rmdir missing/.", rmdir("missing/."));
  int at = open(".", O_RDONLY | O_DIRECTORY);
  say("unlinkat d/.", unlinkat(at, "d/.", AT_REMOVEDIR));
  say("open d O_CREAT", open("d", O_RDONLY | O_CREAT, 0644));
  say("open d O_CREAT O_EXCL", open("d", O_RDONLY | O_CREAT | O_EXCL, 0644));
  say("rmdir d", rmdir("d"));
  struct rlimit limit;
  getrlimit(RLIMIT_NOFILE, &limit);
  limit.rlim_cur = 40;
  say("setrlimit", setrlimit(RLIMIT_NOFILE, &limit));
  say("F_DUPFD 39", fcntl(1, F_DUPFD, 39));
  say("F_DUPFD 39 again", fcntl(1, F_DUPFD, 39));
  say("F_DUPFD 40", fcntl(1, F_DUPFD, 40));
  say("F_DUPFD_CLOEXEC 1000", fcntl(1, F_DUPFD_CLOEXEC, 1000));
  say("F_DUPFD -1", fcntl(1, F_DUPFD, -1));
  say("dup2 40", dup2(1, 40));
  if (fork() == 0) {
    say("child F_DUPFD 40", fcntl(1, F_DUPFD, 40));
    execl("/proc/self/exe", argv[0], "again", (char *)0);
    _exit(1);
  }
  wait(0);
  unlink("f");
  return 0;
}
