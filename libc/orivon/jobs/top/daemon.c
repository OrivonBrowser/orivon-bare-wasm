// daemon() needs fork, which only the build with fork has; the other answers as a fork that fails.
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

int daemon(int nochdir, int noclose) {
#ifdef __wasm_exception_handling__
  errno = ENOSYS;
  return -1;
#else
  if (!nochdir && chdir("/")) return -1;
  if (!noclose) {
    int fd = open("/dev/null", O_RDWR);
    if (fd < 0) return -1;
    int failed = dup2(fd, 0) < 0 || dup2(fd, 1) < 0 || dup2(fd, 2) < 0;
    if (fd > 2) close(fd);
    if (failed) return -1;
  }
  // The first parent ends only once the child has its own session: the host's program is over when nothing but its
  // own session is left.
  int made[2];
  if (pipe(made)) return -1;
  char byte = 0;
  pid_t child = fork();
  if (child < 0) return -1;
  if (child > 0) {
    close(made[1]);
    read(made[0], &byte, 1);
    _exit(0);
  }
  close(made[0]);
  int session = setsid();
  write(made[1], &byte, 1);
  close(made[1]);
  if (session < 0) return -1;
  // The second fork leaves a process that leads no session, so it cannot take a controlling terminal.
  switch (fork()) {
    case 0: break;
    case -1: return -1;
    default: _exit(0);
  }
  return 0;
#endif
}
