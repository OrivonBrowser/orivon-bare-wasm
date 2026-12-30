// What a size cannot be set on, and the error each gives.
// covers: f:open
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/mman.h>
#include <unistd.h>

static void show (const char *name, int fd)
{
  errno = 0;
  int r = ftruncate (fd, 8);
  printf ("%s %d %d\n", name, r, errno == EINVAL);
}

int main (void)
{
  int fd = open ("truncate.tmp", O_CREAT | O_TRUNC | O_WRONLY, 0600);
  close (fd);
  show ("read only", open ("truncate.tmp", O_RDONLY));
  show ("folder", open (".", O_RDONLY));
  int shared = shm_open ("/orivon-truncate", O_CREAT | O_RDONLY, 0600);
  show ("shared memory read only", shared);
  shm_unlink ("/orivon-truncate");
  unlink ("truncate.tmp");
  return 0;
}
