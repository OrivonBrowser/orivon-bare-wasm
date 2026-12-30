// What cannot be mapped, and the error each gives.
// covers: f:open
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <unistd.h>

static void show (const char *name, int fd, int prot)
{
  errno = 0;
  void *at = mmap (NULL, 1024, prot, MAP_SHARED, fd, 0);
  printf ("%s %d %s\n", name, at == MAP_FAILED, errno == ENODEV ? "ENODEV" : errno == EACCES ? "EACCES" : "other");
}

int main (void)
{
  int ends[2], pair[2];
  pipe (ends);
  socketpair (AF_UNIX, SOCK_STREAM, 0, pair);
  show ("pipe", ends[0], PROT_READ);
  show ("write end", ends[1], PROT_READ);
  show ("socket", pair[0], PROT_READ);
  show ("folder", open (".", O_RDONLY), PROT_READ);
  return 0;
}
