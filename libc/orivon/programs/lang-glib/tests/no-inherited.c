// build: fork
// A daemon checks that no descriptor above the standard three would reach a child, and closes all of them: D-Bus and
// GLib do. Here the folders the program starts in have numbers of their own, which must pass that check.
// covers: f:open
#include <fcntl.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

static int inherited (void)
{
  int found = 0;
  for (int fd = 3; fd < 256; fd++) {
    int flags = fcntl(fd, F_GETFD);
    if (flags >= 0 && !(flags & FD_CLOEXEC)) found++;
  }
  return found;
}

int main (void)
{
  printf("inherited %d\n", inherited());
  for (int fd = 3; fd < 256; fd++) close(fd);
  printf("after closing all %d\n", inherited());
  close(open("made", O_CREAT | O_WRONLY, 0644));
  printf("a path opens %d\n", open("made", O_RDONLY) >= 0);
  fflush(stdout);
  pid_t child = fork();
  if (child == 0) {
    printf("child finds %d, opens %d\n", inherited() >= 0, open("made", O_RDONLY) >= 0);
    return 0;
  }
  waitpid(child, NULL, 0);
  return 0;
}
