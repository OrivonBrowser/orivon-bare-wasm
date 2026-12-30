// asctime of a year that does not fit its text: asctime_r answers NULL with EOVERFLOW, and nothing ends the program.
// covers: f:asctime f:asctime_r f:ctime f:ctime_r
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

int main(void) {
  struct tm tm = { .tm_year = 100, .tm_mon = 0, .tm_mday = 2, .tm_wday = 0 };
  char buf[64];
  printf("asctime_r: %s", asctime_r(&tm, buf) ? buf : "NULL\n");
  printf("asctime: %s", asctime(&tm));
  tm.tm_year = 100000;
  errno = 0;
  const char *a = asctime_r(&tm, buf);
  printf("asctime_r long year: %s, EOVERFLOW %d\n", a ? "text" : "NULL", errno == EOVERFLOW);
  printf("asctime long year: %s", asctime(&tm) ? asctime(&tm) : "NULL\n");
  tm.tm_year = INT_MAX;
  errno = 0;
  const char *b = asctime(&tm);
  printf("asctime INT_MAX: %s, EOVERFLOW %d\n", b ? "text" : "NULL", errno == EOVERFLOW);
  errno = 0;
  const char *c = asctime_r(&tm, buf);
  printf("asctime_r INT_MAX: %s, EOVERFLOW %d\n", c ? "text" : "NULL", errno == EOVERFLOW);
  time_t t = 86400;
  printf("ctime_r: %s", ctime_r(&t, buf) ? "text\n" : "NULL\n");
  printf("ctime: %.7s\n", ctime(&t));
  time_t far = (time_t)1 << 55;
  printf("ctime_r far: %s\n", ctime_r(&far, buf) ? "text" : "NULL");
  printf("ctime far: %s\n", ctime(&far) ? "text" : "NULL");
  return 0;
}
