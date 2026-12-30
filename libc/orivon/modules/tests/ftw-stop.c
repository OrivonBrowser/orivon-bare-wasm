// nftw and ftw stopped by their callback at a folder leave no descriptor open.
// covers: f:nftw f:ftw
#include <fcntl.h>
#include <ftw.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

static int calls;
static int at_second(const char *p, const struct stat *s, int t, struct FTW *f) { return ++calls % 2 == 0 ? 7 : 0; }
static int at_first(const char *p, const struct stat *s, int t, struct FTW *f) { return 7; }
static int old_second(const char *p, const struct stat *s, int t) { return ++calls % 2 == 0 ? 7 : 0; }

static int next_descriptor(void) {
  int fd = open("t", O_RDONLY);
  close(fd);
  return fd;
}

int main(void) {
  mkdir("t", 0755);
  mkdir("t/inner", 0755);
  int before = next_descriptor(), r = 0;
  for (int i = 0; i < 40; i++) r = nftw("t", at_first, 8, FTW_PHYS);
  printf("nftw stopped at the root: %d, leaked %d\n", r, next_descriptor() - before);
  calls = 0;
  for (int i = 0; i < 40; i++) r = nftw("t", at_second, 8, FTW_PHYS);
  printf("nftw stopped at a folder inside: %d, leaked %d\n", r, next_descriptor() - before);
  calls = 0;
  for (int i = 0; i < 40; i++) r = ftw("t", old_second, 8);
  printf("ftw stopped at a folder inside: %d, leaked %d\n", r, next_descriptor() - before);
  rmdir("t/inner");
  rmdir("t");
  return 0;
}
