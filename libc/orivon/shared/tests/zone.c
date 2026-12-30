// gettimeofday fills the zone it is given, which programs read to write local times.
// covers: f:gettimeofday
#define _GNU_SOURCE
#include <stdio.h>
#include <string.h>
#include <sys/time.h>

int main(void) {
  struct timeval tv;
  struct timezone tz;
  memset(&tz, 0x5a, sizeof tz);
  printf("gettimeofday %d\n", gettimeofday(&tv, &tz));
  printf("zone %d %d\n", tz.tz_minuteswest, tz.tz_dsttime);
  printf("after 2020 %d\n", tv.tv_sec > 1577836800);
  return 0;
}
