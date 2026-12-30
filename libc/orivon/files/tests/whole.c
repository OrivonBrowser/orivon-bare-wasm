// One read and one write of a regular file move all of it, however large.
// covers: f:read f:readv f:write f:writev
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/uio.h>
#include <unistd.h>

#define SIZE (40 * 1000 * 1000)

int main (void)
{
  char *out = malloc (SIZE), *in = malloc (SIZE);
  for (int i = 0; i < SIZE; i++) out[i] = (char)(i * 31 + i / 65536);
  int fd = open ("whole.tmp", O_CREAT | O_TRUNC | O_RDWR, 0600);
  printf ("write %d\n", write (fd, out, SIZE) == SIZE);
  lseek (fd, 0, SEEK_SET);
  printf ("read %d\n", read (fd, in, SIZE) == SIZE);
  int same = 1;
  for (int i = 0; i < SIZE; i++) same &= in[i] == out[i];
  printf ("same %d\n", same);
  struct iovec parts[2] = { { out, 100 }, { out + 100, SIZE - 100 } };
  lseek (fd, 0, SEEK_SET);
  printf ("writev %d\n", writev (fd, parts, 2) == SIZE);
  lseek (fd, 0, SEEK_SET);
  struct iovec into[2] = { { in, 20000000 }, { in + 20000000, SIZE - 20000000 } };
  printf ("readv %d\n", readv (fd, into, 2) == SIZE);
  for (int i = 0; i < SIZE; i++) same &= in[i] == out[i];
  printf ("same %d\n", same);
  unlink ("whole.tmp");
  return 0;
}
