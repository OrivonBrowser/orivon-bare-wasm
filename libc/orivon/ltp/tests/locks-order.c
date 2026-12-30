// A record lock or unlock is seen by the next process as soon as the pipe says it was made.
// build: fork
// covers: f:fcntl o:F_SETLK o:F_GETLK
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>
#include <sys/wait.h>
static int set(int fd, int type, int cmd) { struct flock l = {0}; l.l_type = type; l.l_start = 10; l.l_len = 5; return fcntl(fd, cmd, &l); }
int main(void) {
  int p[2], q[2]; char c; pipe(p); pipe(q);
  int fd = open("f", O_CREAT | O_RDWR, 0600); write(fd, "0123456789012345678901234", 25);
  int bad = 0, notseen = 0;
  if (fork() == 0) {
    for (int i = 0; i < 100; i++) {
      read(p[0], &c, 1); /* parent holds a write lock */
      struct flock l = {0}; l.l_type = F_WRLCK; l.l_start = 10; l.l_len = 5; fcntl(fd, F_GETLK, &l);
      if (l.l_type != F_WRLCK) notseen++;
      write(q[1], "a", 1);
      read(p[0], &c, 1); /* parent has unlocked */
      if (set(fd, F_WRLCK, F_SETLK)) bad++; else set(fd, F_UNLCK, F_SETLK);
      write(q[1], "b", 1);
    }
    printf("child: lock not seen %d, refused after unlock %d\n", notseen, bad); exit(0);
  }
  int pbad = 0;
  for (int i = 0; i < 100; i++) {
    if (set(fd, F_WRLCK, F_SETLK)) pbad++;
    write(p[1], "a", 1); read(q[0], &c, 1);
    set(fd, F_UNLCK, F_SETLK);
    write(p[1], "b", 1); read(q[0], &c, 1);
  }
  wait(0); printf("parent: lock refused %d\n", pbad); unlink("f");
}
