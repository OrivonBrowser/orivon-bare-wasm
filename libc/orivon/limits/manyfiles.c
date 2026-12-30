// Run by hand in a tab with a fork build; the time of each batch shows what grows with the count.
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
int main(int argc, char **argv) {
  setvbuf(stdout, 0, _IOLBF, 0);
  int n = argc > 1 ? atoi(argv[1]) : 2000, batch = n / 10; char p[64]; mkdir("/tmp/many", 0700);
  double t = now();
  for (int i = 0; i < n; i++) { sprintf(p, "/tmp/many/f%d", i); int f = open(p, O_CREAT | O_WRONLY | O_EXCL, 0600); if (f < 0) { printf("create %d %s\n", i, strerror(errno)); break; } write(f, p, strlen(p)); close(f); if ((i + 1) % batch == 0) { fprintf(stderr, "create %d: %.1f ms each\n", i + 1, (now() - t) * 1000 / batch); t = now(); } }
  t = now(); DIR *d = opendir("/tmp/many"); int seen = 0; struct dirent *e; while ((e = readdir(d))) if (e->d_name[0] == 'f') seen++; closedir(d);
  printf("listed %d\n", seen); fprintf(stderr, "list %.0f ms\n", (now() - t) * 1000);
  t = now(); long bytes = 0; for (int i = 0; i < n; i++) { struct stat s; sprintf(p, "/tmp/many/f%d", i); if (stat(p, &s) == 0) bytes += s.st_size; if ((i + 1) % batch == 0) { fprintf(stderr, "stat %d: %.2f ms each\n", i + 1, (now() - t) * 1000 / batch); t = now(); } }
  printf("sizes %ld\n", bytes);
  t = now(); int gone = 0; for (int i = 0; i < n; i++) { sprintf(p, "/tmp/many/f%d", i); gone += unlink(p) == 0; if ((i + 1) % batch == 0) { fprintf(stderr, "unlink %d: %.1f ms each\n", i + 1, (now() - t) * 1000 / batch); t = now(); } }
  printf("unlinked %d rmdir %d\n", gone, rmdir("/tmp/many"));
  return 0;
}
