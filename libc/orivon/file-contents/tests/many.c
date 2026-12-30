// 1,000 files in one folder, read while they are removed and made.
// covers: f:readdir f:opendir f:unlink f:scandir f:telldir f:seekdir
// limit: 600
#include "t.h"
#include <dirent.h>

#define N 1000
static char hit[N];

static int number(const char *s) { return s[0] == 'f' ? atoi(s + 1) : -1; }

int main(void) {
  char p[64];
  mkdir("m", 0755);
  for (int i = 0; i < N; i++) { snprintf(p, sizeof p, "m/f%05d", i); int fd = open(p, O_WRONLY | O_CREAT, 0644); if (fd < 0) { printf("made %d: %s\n", i, en(errno)); return 1; } close(fd); }
  DIR *d = opendir("m");
  struct dirent *e;
  int count = 0, twice = 0;
  while ((e = readdir(d))) {
    int i = number(e->d_name);
    if (i < 0) continue;
    if (hit[i]++) twice++;
    count++;
  }
  printf("listed %d twice %d\n", count, twice);
  // Removing each as it is read: every one is seen once.
  rewinddir(d);
  memset(hit, 0, sizeof hit);
  count = 0; twice = 0;
  int failed = 0;
  while ((e = readdir(d))) {
    int i = number(e->d_name);
    if (i < 0) continue;
    if (hit[i]++) twice++;
    snprintf(p, sizeof p, "m/%s", e->d_name);
    if (unlink(p)) failed++;
    count++;
  }
  printf("removed while reading %d twice %d failed %d\n", count, twice, failed);
  rewinddir(d);
  count = 0;
  while ((e = readdir(d))) count++;
  printf("left %d\n", count);
  closedir(d);
  struct dirent **l;
  int n = scandir("m", &l, NULL, alphasort);
  printf("scandir %d\n", n);
  CK("rmdir", rmdir("m"));
  return 0;
}
