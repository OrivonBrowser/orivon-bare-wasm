// build: eh
// covers: b:44 b:45
// Times past 2038 and files past 4 GB: the numbers hold them.
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define OK(name, cond) printf("%s: %s\n", name, (cond) ? "yes" : "NO")

int main(void) {
  OK("time_t 64 bits", sizeof(time_t) == 8);
  OK("off_t 64 bits", sizeof(off_t) == 8);
  time_t t = 4102444800LL; // 2100-01-01
  struct tm tm; gmtime_r(&t, &tm);
  printf("2100: %d-%d-%d yday %d wday %d\n", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_yday, tm.tm_wday);
  OK("timegm back", timegm(&tm) == t);
  char buf[64]; strftime(buf, sizeof buf, "%Y %s", &tm); printf("strftime has year: %s\n", !strncmp(buf, "2100", 4) ? "yes" : buf);
  int fd = open("big.tmp", O_RDWR | O_CREAT | O_TRUNC, 0600);
  struct timespec ts[2] = {{t, 0}, {t + 5, 0}};
  OK("set time 2100", futimens(fd, ts) == 0);
  struct stat st; fstat(fd, &st);
  OK("file keeps 2100", st.st_mtime == t + 5 && st.st_atime == t);
  off_t five = 5LL << 30;
  OK("lseek past 4GB", lseek(fd, five, SEEK_SET) == five);
  OK("write there", write(fd, "high", 4) == 4);
  fstat(fd, &st);
  OK("size past 4GB", st.st_size == five + 4);
  char c[8] = {0};
  OK("pread there", pread(fd, c, 4, five) == 4 && !memcmp(c, "high", 4));
  OK("low part zero", pread(fd, c, 4, 1LL << 32) == 4 && !c[0] && !c[3]);
  long P = sysconf(_SC_PAGESIZE);
  char *m = mmap(NULL, P, PROT_READ, MAP_SHARED, fd, five);
  OK("map past 4GB", m != MAP_FAILED && !memcmp(m, "high", 4));
  if (m != MAP_FAILED) munmap(m, P);
  OK("truncate back", ftruncate(fd, 3) == 0 && !fstat(fd, &st) && st.st_size == 3);
  unlink("big.tmp");
  return 0;
}
