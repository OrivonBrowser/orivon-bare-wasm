// covers: f:opendir f:readdir f:unlink f:scandir
// limit: 500
#define _GNU_SOURCE
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
// Many files in one folder: each listed once, by readdir and by scandir in order, and all taken away.
#define N 5000
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  mkdir("/tmp/limc", 0700); char n[64]; int bad = 0; double s = now();
  for (int i = 0; i < N; i++) { sprintf(n, "/tmp/limc/f%06d", i); int f = open(n, O_CREAT | O_WRONLY, 0600); if (f < 0) bad++; close(f); }
  fprintf(stderr, "made %.1f s\n", now() - s); s = now();
  printf("made bad %d\n", bad);
  static char seen[N]; int count = 0, twice = 0; DIR *d = opendir("/tmp/limc"); struct dirent *de;
  while ((de = readdir(d))) if (de->d_name[0] == 'f') { int i = atoi(de->d_name + 1); twice += seen[i]++; count++; }
  printf("read %d twice %d\n", count, twice);
  rewinddir(d); long mid = 0; char at_mid[64] = ""; for (int i = 0; i < 3000; i++) { if (i == 2000) mid = telldir(d); de = readdir(d); if (i == 2000) strcpy(at_mid, de->d_name); }
  seekdir(d, mid); de = readdir(d); printf("seekdir same %d\n", !strcmp(de->d_name, at_mid)); closedir(d);
  struct dirent **l; int k = scandir("/tmp/limc", &l, 0, alphasort); printf("scandir %d first %s last %s\n", k, l[2]->d_name, l[k - 1]->d_name);
  fprintf(stderr, "listed %.1f s\n", now() - s); s = now();
  /* taken away while being read */
  d = opendir("/tmp/limc"); int gone = 0; while ((de = readdir(d))) if (de->d_name[0] == 'f') gone += unlinkat(dirfd(d), de->d_name, 0) == 0; closedir(d);
  printf("unlinked %d rmdir %d\n", gone, rmdir("/tmp/limc"));
  fprintf(stderr, "removed %.1f s\n", now() - s);
  return 0;
}
