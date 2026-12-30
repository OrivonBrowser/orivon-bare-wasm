// A stream opened or written on what is not a terminal leaves errno alone: programs print $! or strerror(errno) after
// their output and expect no "Not a tty" there.
// covers: f:pipe
#include <errno.h>
#include <stdio.h>
#include <unistd.h>

int main(void) {
  int p[2];
  if (pipe(p)) return 1;
  errno = 0;
  FILE *out = fdopen(p[1], "w");
  fputs("x", out);
  fflush(out);
  int after = errno;
  errno = 0;
  FILE *file = fopen("made", "w");
  fputs("y", file);
  fclose(file);
  int written = errno;
  errno = 0;
  puts("a line on a pipe");
  fflush(stdout);
  int standard = errno;
  printf("pipe %d, file %d, stdout %d\n", after, written, standard);
  return 0;
}
