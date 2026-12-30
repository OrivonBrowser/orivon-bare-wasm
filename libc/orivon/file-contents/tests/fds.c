// dup, dup2, dup3 and fcntl's commands on files.
// build: fork
// covers: f:dup f:dup2 f:dup3 f:fcntl f:close
#include "t.h"
#include <sys/wait.h>

int main(int argc, char **argv) {
  char b[16] = {0};
  if (argc > 1 && !strcmp(argv[1], "after")) {
    CK("kept after exec", fcntl(atoi(argv[2]), F_GETFD));
    CK("cloexec gone", fcntl(atoi(argv[3]), F_GETFD));
    CK("offset shared through exec", lseek(atoi(argv[2]), 0, SEEK_CUR));
    return 0;
  }
  put("f", "0123456789");
  int fd = open("f", O_RDWR), c, d;
  CKFD("dup", c, dup(fd));
  CK("read one", read(fd, b, 3));
  CK("offset shared", lseek(c, 0, SEEK_CUR));
  CK("dup clears cloexec", (fcntl(fd, F_SETFD, FD_CLOEXEC), d = dup(fd), fcntl(d, F_GETFD)));
  close(d);
  CK("set it back", fcntl(fd, F_SETFD, 0));
  CK("status flags shared", (fcntl(c, F_SETFL, O_APPEND), fcntl(fd, F_GETFL) & O_APPEND ? 1 : 0));
  fcntl(c, F_SETFL, 0);
  CK("close the dup", close(c));
  CK("first still reads", read(fd, b, 1));
  CK("dup bad", dup(99));
  CK("dup -1", dup(-1));
  CK("dup2 to 20", dup2(fd, 20));
  CK("read via 20", read(20, b, 1));
  CK("dup2 same", dup2(20, 20));
  CK("dup2 same bad", dup2(99, 99));
  CK("dup2 bad source", dup2(99, 20));
  CK("20 survives", fcntl(20, F_GETFD));
  CK("dup2 negative", dup2(fd, -1));
  CK("dup2 huge", dup2(fd, 1000000000));
  put("g", "G");
  int g = open("g", O_RDONLY);
  CK("dup2 over an open one", dup2(g, 20));
  memset(b, 0, sizeof b);
  CK("read", read(20, b, 4)); printf("  %s\n", b);
  close(g); close(20);
  CK("dup3", dup3(fd, 21, O_CLOEXEC));
  CK("its cloexec", fcntl(21, F_GETFD));
  CK("dup3 same", dup3(21, 21, 0));
  CK("dup3 bad flag", dup3(fd, 22, O_APPEND));
  CK("dup3 0", dup3(fd, 22, 0));
  CK("its cloexec", fcntl(22, F_GETFD));
  close(21); close(22);
  CK("F_DUPFD at least 30", fcntl(fd, F_DUPFD, 30));
  CK("again takes next", fcntl(fd, F_DUPFD, 30));
  CK("F_DUPFD_CLOEXEC", fcntl(fd, F_DUPFD_CLOEXEC, 40));
  CK("its flag", fcntl(40, F_GETFD));
  CK("F_DUPFD negative", fcntl(fd, F_DUPFD, -1));
  CK("F_DUPFD huge", fcntl(fd, F_DUPFD, 1000000000));
  close(30); close(31); close(40);
  CK("F_SETFL ignores access mode", (fcntl(fd, F_SETFL, O_WRONLY), fcntl(fd, F_GETFL) & O_ACCMODE));
  CK("F_SETFL nonblock", (fcntl(fd, F_SETFL, O_NONBLOCK), fcntl(fd, F_GETFL) & O_NONBLOCK ? 1 : 0));
  fcntl(fd, F_SETFL, 0);
  CK("bad command", fcntl(fd, 4000));
  CK("bad fd", fcntl(99, F_GETFL));
  CK("F_GETOWN", fcntl(fd, F_GETOWN));
  CK("F_SETOWN", fcntl(fd, F_SETOWN, getpid()));
  CK("F_GETOWN after", fcntl(fd, F_GETOWN) == getpid());
  CK("F_GETSIG", fcntl(fd, F_GETSIG));
  CK("F_GETPIPE_SZ of a file", fcntl(fd, F_GETPIPE_SZ));
  int p[2]; pipe(p);
  CK("F_GETPIPE_SZ", fcntl(p[0], F_GETPIPE_SZ) >= 4096);
  CK("F_SETPIPE_SZ", fcntl(p[0], F_SETPIPE_SZ, 100000) >= 100000);
  CK("dup of a pipe end", (c = dup(p[1]), close(p[1]), write(c, "q", 1)));
  CK("read it", read(p[0], b, 4));
  close(c);
  CK("end after the last writer", read(p[0], b, 4));
  // Across fork and exec.
  lseek(fd, 0, SEEK_SET);
  fflush(stdout);
  pid_t pid = fork();
  if (pid == 0) { read(fd, b, 4); _exit(0); }
  waitpid(pid, 0, 0);
  CK("child moved the offset", lseek(fd, 0, SEEK_CUR));
  int keep = dup(fd), drop = open("f", O_RDONLY | O_CLOEXEC);
  char one[16], two[16];
  snprintf(one, sizeof one, "%d", keep);
  snprintf(two, sizeof two, "%d", drop);
  fflush(stdout);
  execl("/proc/self/exe", argv[0], "after", one, two, (char *)0);
  CK("exec", -1);
  return 0;
}
