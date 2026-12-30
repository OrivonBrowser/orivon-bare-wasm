// What a program is told when a call cannot do what it asks: the folder it is in with no room given for it, a
// descriptor used the wrong way round, memory that is not the program's, and what a pipe holds, seen from both ends.
// covers: f:getcwd f:pipe f:unlinkat f:write
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/uio.h>
#include <unistd.h>
#include "errname.h"

static const char *said(long result) { return result < 0 ? errname(errno) : "ok"; }

int main(void) {
  char *where = getcwd(NULL, 4096), *any = getcwd(NULL, 0);
  printf("getcwd(NULL, 4096): %s\n", where && where[0] == '/' ? "the folder" : "nothing");
  printf("getcwd(NULL, 0): %s\n", any && any[0] == '/' ? "the folder" : "nothing");
  errno = 0;
  printf("getcwd(NULL, 1): %s\n", getcwd(NULL, 1) ? "ok" : errname(errno));
  char one;
  errno = 0;
  printf("getcwd(buffer, 0): %s\n", getcwd(&one, 0) ? "ok" : errname(errno));
  free(where);
  free(any);

  int ends[2], held = -1;
  if (pipe(ends)) return 1;
  char byte = 'x';
  printf("write to the reading end: %s\n", said(write(ends[0], &byte, 1)));
  printf("read from the writing end: %s\n", said(read(ends[1], &byte, 1)));
  write(ends[1], "abc", 3);
  int asked = ioctl(ends[1], FIONREAD, &held);
  printf("FIONREAD on the writing end: %s %d\n", said(asked), held);

  int file = open("refusals.tmp", O_CREAT | O_WRONLY | O_TRUNC, 0600);
  printf("read of a file opened to write: %s\n", said(read(file, &byte, 1)));
  volatile long far = -16;
  printf("write from memory that is not there: %s\n", said(write(file, (void *)far, 8)));
  struct iovec pieces = { (void *)far, 8 };
  printf("writev from memory that is not there: %s\n", said(writev(file, &pieces, 1)));
  close(file);
  file = open("refusals.tmp", O_RDONLY);
  printf("write to a file opened to read: %s\n", said(write(file, &byte, 1)));
  close(file);
  printf("unlinkat with a flag it has not: %s\n", said(unlinkat(AT_FDCWD, "refusals.tmp", 9999)));
  unlink("refusals.tmp");
  return 0;
}
