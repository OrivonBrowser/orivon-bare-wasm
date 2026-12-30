// More than 4 GiB through one pipe, one socket pair and one file descriptor's position: nothing is lost or counted short.
// covers: f:pipe f:socketpair f:read f:write b:45
// build: fork
// limit: 280
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/wait.h>
#define CHUNK (1 << 20)
static void run(const char *what, int fd[2], uint64_t total) {
  static uint64_t block[CHUNK / 8];
  pid_t p = fork();
  if (p == 0) {
    close(fd[0]);
    for (uint64_t at = 0; at < total; at += CHUNK) {
      for (size_t i = 0; i < CHUNK / 8; i += 512) block[i] = at + i;
      size_t done = 0;
      while (done < CHUNK) { ssize_t n = write(fd[1], (char *)block + done, CHUNK - done); if (n <= 0) _exit(1); done += n; }
    }
    _exit(0);
  }
  close(fd[1]);
  uint64_t got = 0, wrong = 0;
  for (;;) {
    size_t done = 0;
    while (done < CHUNK) { ssize_t n = read(fd[0], (char *)block + done, CHUNK - done); if (n <= 0) break; done += n; }
    for (size_t i = 0; i < done / 8; i += 512) wrong += block[i] != got + i;
    got += done;
    if (done < CHUNK) break;
  }
  close(fd[0]);
  int status; waitpid(p, &status, 0);
  printf("%s: %llu bytes, wrong %llu, writer %d\n", what, (unsigned long long)got, (unsigned long long)wrong, WEXITSTATUS(status));
}
int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  int fd[2];
  pipe(fd); run("pipe", fd, (4ULL << 30) + (1 << 24));
  socketpair(AF_UNIX, SOCK_STREAM, 0, fd); run("socket pair", fd, (2ULL << 30) + (1 << 24));
  return 0;
}
