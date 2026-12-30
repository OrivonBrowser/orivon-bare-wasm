// Changing the owner, mode or times of a file while another process removes its name and makes it again: the call succeeds or
// finds no file, and never says the disk is read-only.
// build: fork
// limit: 60
// covers: f:chown f:fchown f:chmod f:utime
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <utime.h>

static int odd;
static void see(int r) { if (r < 0 && errno != ENOENT) { odd++; if (odd < 4) perror("unexpected"); } }

int main(void) {
  uid_t u = getuid();
  gid_t g = getgid();
  mkdir("race", 0700);
  pid_t other = fork();
  if (other == 0) {
    /* Not for ever where the parent was killed. */
    for (time_t end = time(0) + 50; time(0) < end;) {
      int fd = open("race/f", O_CREAT | O_WRONLY, 0600);
      if (fd >= 0) close(fd);
      unlink("race/f");
    }
  }
  /* Every call goes to the disk: some disks and computers take many times as long as others. */
  for (time_t i = 0, end = time(0) + 20; i < 400 && time(0) < end; i++) {
    int fd = open("race/f", O_CREAT | O_RDWR, 0600);
    if (fd < 0) continue;
    see(fchown(fd, u, g));
    see(fchmod(fd, 0600));
    see(futimes(fd, 0));
    see(chown("race/f", u, g));
    see(chmod("race/f", 0600));
    see(utime("race/f", 0));
    close(fd);
  }
  kill(other, SIGKILL);
  waitpid(other, 0, 0);
  unlink("race/f");
  printf("unexpected errors %d\n", odd);
  printf("rmdir %d\n", rmdir("race"));
  return 0;
}
