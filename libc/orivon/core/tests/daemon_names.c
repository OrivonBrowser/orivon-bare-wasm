// Names a daemon such as vsftpd uses without asking for GNU's: F_SETOWN is POSIX, the utmpx files are glibc's.
// covers: f:fcntl f:getpid f:pipe
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>
#include <utmpx.h>

int main(void) {
  int ends[2];
  if (pipe(ends)) return 1;
  int set = fcntl(ends[0], F_SETOWN, getpid());
  printf("%d %d\n", set, fcntl(ends[0], F_GETOWN) == getpid());
  printf("%s %s\n", WTMPX_FILE, UTMPX_FILE);
  return 0;
}
