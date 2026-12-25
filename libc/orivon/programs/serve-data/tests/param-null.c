// What a program gets from sys/param.h alone: glibc's defines NULL, and checks of configure scripts rely on it.
#include <sys/param.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fts.h>
int main(void) {
  char *const paths[2] = {".", NULL};
  FTS *f = fts_open(paths, FTS_PHYSICAL | FTS_NOCHDIR | FTS_NOSTAT, NULL);
  return f && fts_read(f) && fts_close(f) == 0 ? 0 : 1;
}
