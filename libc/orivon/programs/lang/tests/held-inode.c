// A file that is unlinked while open, or a socket while bound, keeps its inode number: the next file at that name has another.
// asyncio removes a Unix socket only if the number at its path is still the one it bound.
// covers: f:bind
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

static ino_t ino(const char *path) { struct stat st; return stat(path, &st) == 0 ? st.st_ino : 0; }

static int bound(const char *path)
{
  struct sockaddr_un at = { .sun_family = AF_UNIX };
  int fd = socket(AF_UNIX, SOCK_STREAM, 0);
  strcpy(at.sun_path, path);
  if (bind(fd, (struct sockaddr *)&at, sizeof at) != 0) perror("bind");
  return fd;
}

int main(void)
{
  int held = open("plain", O_CREAT | O_WRONLY, 0600);
  ino_t first = ino("plain");
  unlink("plain");
  close(open("plain", O_CREAT | O_WRONLY, 0600));
  printf("open file: new number %d\n", ino("plain") != first);
  close(held);

  int one = bound("sock");
  first = ino("sock");
  unlink("sock");
  int two = bound("sock");
  printf("bound socket: new number %d\n", ino("sock") != first);
  close(one);
  close(two);
  unlink("sock");
  unlink("plain");
  return 0;
}
