// A file made where another was removed keeps one number: open, written, closed and after, as `tail -F`, make and git compare it.
// covers: f:stat f:fstat f:unlink
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

int main(void) {
  const char *name = "again";
  close(open(name, O_WRONLY | O_CREAT, 0644));
  unlink(name);
  for (int round = 0; round < 3; round++) {
    struct stat made, by_fd, written, closed, later;
    int fd = open(name, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    stat(name, &made);
    fstat(fd, &by_fd);
    write(fd, "done\n", 5);
    stat(name, &written);
    close(fd);
    stat(name, &closed);
    usleep(200000);
    stat(name, &later);
    printf("round %d: fstat %d written %d closed %d later %d size %d\n", round, by_fd.st_ino == made.st_ino, written.st_ino == made.st_ino, closed.st_ino == made.st_ino,
           later.st_ino == made.st_ino, (int)later.st_size);
    unlink(name);
  }
  return 0;
}
