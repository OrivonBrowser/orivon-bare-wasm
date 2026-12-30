// covers: l:26
// limit: 250
#define _GNU_SOURCE
#include <errno.h>
#include "en.h"
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/resource.h>
#include <stdlib.h>
/* 900 files held open for writing at once: each is appended to in turn, renamed, unlinked while open. */
#define N 900
int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  static int fd[N]; char name[80], name2[80], b[64];
  struct rlimit l = {2000, 4096}; getrlimit(RLIMIT_NOFILE, &l); l.rlim_cur = 1024; setrlimit(RLIMIT_NOFILE, &l);
  mkdir("/tmp/limw", 0700);
  for (int i = 0; i < N; i++) { sprintf(name, "/tmp/limw/f%d", i); fd[i] = open(name, O_CREAT | O_TRUNC | O_RDWR, 0600); if (fd[i] < 0) { printf("open %d %s\n", i, en(errno)); return 1; } }
  printf("open %d\n", N);
  int bad = 0;
  for (int round = 0; round < 3; round++) for (int i = 0; i < N; i++) { int n = sprintf(b, "r%d;", round); if (write(fd[i], b, n) != n) bad++; }
  printf("bad writes %d\n", bad);
  /* renamed while the host may have closed it behind */
  for (int i = 0; i < N; i += 3) { sprintf(name, "/tmp/limw/f%d", i); sprintf(name2, "/tmp/limw/g%d", i); if (rename(name, name2)) bad++; }
  for (int i = 1; i < N; i += 3) { sprintf(name, "/tmp/limw/f%d", i); if (unlink(name)) bad++; }
  for (int i = 2; i < N; i += 3) { sprintf(name, "/tmp/limw/f%d", i); if (chmod(name, 0)) bad++; }
  printf("bad moves %d\n", bad);
  bad = 0; for (int i = 0; i < N; i++) if (write(fd[i], "end", 3) != 3) bad++;
  printf("bad late writes %d\n", bad);
  bad = 0; int first = -1; for (int i = 0; i < N; i++) { memset(b, 0, sizeof b); if (pread(fd[i], b, sizeof b, 0) != 12 || memcmp(b, "r0;r1;r2;end", 12)) { bad++; if (first < 0) { first = i; printf("first bad %d '%s' %s\n", i, b, en(errno)); } } }
  printf("bad contents %d\n", bad);
  struct stat st; bad = 0; for (int i = 0; i < N; i++) if (fstat(fd[i], &st) || st.st_size != 12 || st.st_nlink != (i % 3 == 1 ? 0 : 1)) bad++;
  printf("bad fstat %d\n", bad);
  bad = 0; for (int i = 0; i < N; i++) if (close(fd[i])) bad++;
  printf("bad close %d\n", bad);
  for (int i = 0; i < N; i++) { sprintf(name, "/tmp/limw/%s%d", i % 3 == 0 ? "g" : "f", i); if (i % 3 != 1) unlink(name); }
  printf("rmdir %d\n", rmdir("/tmp/limw"));
  return 0;
}
