// covers: b:45 b:44 f:lseek f:pread f:pwrite f:ftruncate
// limit: 250
#define _GNU_SOURCE
#include <errno.h>
#include "en.h"
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/uio.h>
#include <stdlib.h>
static const char *e(long r) { return r >= 0 ? "ok" : en(errno); }
int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  int f = open("/tmp/limbig", O_CREAT | O_TRUNC | O_RDWR, 0600);
  off_t five = 5LL << 30, twenty = 8LL << 30;
  printf("ftruncate 8G %s\n", e(ftruncate(f, twenty)));
  struct stat st; fstat(f, &st); printf("size %lld\n", (long long)st.st_size);
  printf("pwrite at 5G %ld\n", (long)pwrite(f, "five", 4, five));
  char b[16] = {0}; printf("pread %ld %s\n", (long)pread(f, b, 4, five), b);
  printf("pwrite at 8G-2 %ld\n", (long)pwrite(f, "edge", 4, twenty - 2));
  printf("end %lld\n", (long long)lseek(f, 0, SEEK_END));
  long long at = lseek(f, (1LL << 32) + 1, SEEK_SET); long got = read(f, b, 4); printf("seek 4G+1 %lld read %ld zero %d\n", at, got, b[0] == 0);
  printf("append pos %lld\n", (long long)lseek(f, 0, SEEK_CUR));
  struct stat s2; stat("/tmp/limbig", &s2); printf("stat size %lld\n", (long long)s2.st_size);
  printf("seek -1 %s\n", e(lseek(f, -1, SEEK_SET)));
  printf("truncate 3 %s\n", e(truncate("/tmp/limbig", 3))); fstat(f, &st); printf("size %lld\n", (long long)st.st_size);
  printf("trunc -1 %s\n", e(ftruncate(f, -1)));
  FILE *s = fopen("/tmp/limbig", "r+"); int fs = fseeko(s, five, SEEK_SET); printf("fseeko %d ftello %lld\n", fs, (long long)ftello(s)); fputs("Z", s); fclose(s);
  stat("/tmp/limbig", &s2); printf("size %lld\n", (long long)s2.st_size);
  /* a read and a write larger than one transfer of the host */
  size_t n = 40 << 20; char *p = malloc(n), *q = malloc(n); for (size_t i = 0; i < n; i++) p[i] = i * 7 + (i >> 16);
  ftruncate(f, 0); lseek(f, 0, SEEK_SET);
  printf("write 40M %ld\n", (long)write(f, p, n)); lseek(f, 0, SEEK_SET);
  long k = read(f, q, n); printf("read 40M %ld same %d\n", k, !memcmp(p, q, n));
  memset(q, 0, n); k = pread(f, q, n, 0); printf("pread 40M %ld same %d\n", k, !memcmp(p, q, n));
  struct iovec v[1025]; for (int i = 0; i < 1025; i++) v[i] = (struct iovec){p + i, 1};
  printf("writev 1024 %ld\n", (long)writev(f, v, 1024));
  printf("writev 1025 %s\n", e(writev(f, v, 1025)));
  printf("writev -1 %s\n", e(writev(f, v, -1)));
  close(f); printf("unlink %s\n", e(unlink("/tmp/limbig")));
  struct statvfs vf; int sv = statvfs("/tmp", &vf); printf("statvfs %s free>0 %d\n", e(sv), vf.f_bavail > 0);
  /* past 2038 */
  time_t t = 4102444800LL; struct tm tm; gmtime_r(&t, &tm); printf("2100 %d-%d-%d back %lld\n", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, (long long)timegm(&tm));
  close(open("/tmp/limt", O_CREAT | O_WRONLY, 0600));
  struct timespec ts[2] = {{t, 5}, {t, 7}}; printf("utimensat %s", e(utimensat(AT_FDCWD, "/tmp/limt", ts, 0)));
  stat("/tmp/limt", &st); printf(" mtime %lld atime %lld\n", (long long)st.st_mtime, (long long)st.st_atime);
  t = 1LL << 33; ts[0].tv_sec = ts[1].tv_sec = t; printf("utimensat 2^33 %s", e(utimensat(AT_FDCWD, "/tmp/limt", ts, 0))); stat("/tmp/limt", &st); printf(" mtime %lld\n", (long long)st.st_mtime);
  unlink("/tmp/limt");
  return 0;
}
