// mktime(3) in the hour the clocks go through twice, with no word on summer time (tm_isdst -1): which of the two it takes, forwards,
// backwards, asked again for what localtime told, and after a time far away.
// covers: f:mktime f:localtime_r
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static const struct { const char *zone; long long change; } zones[] = {
  {"CET-1CEST,M3.5.0,M10.5.0/3", 1729990800}, {"EST5EDT,M3.2.0,M11.1.0", 1730613600}, {"NZST-12NZDT,M9.5.0,M4.1.0/3", 1712412000},
  {"LHST-10:30LHDT-11,M10.1.0,M4.1.0", 1712415600}, {"<-03>3<-02>,M3.5.0/-2,M10.5.0/-1", 1729990800}};

int main(void) {
  for (int z = 0; z < 5; z++) {
    setenv("TZ", zones[z].zone, 1);
    tzset();
    long long at = zones[z].change;
    printf("%s\n", zones[z].zone);
    for (int way = 0; way < 4; way++) {
      printf(" %s:", way == 0 ? "forwards" : way == 1 ? "backwards" : way == 2 ? "after a winter's day" : "after a summer's day");
      for (int i = 0; i <= 10; i++) {
        time_t t = at - 5400 + (way == 1 ? 10 - i : i) * 1080, back;
        struct tm a, far;
        if (way > 1) {
          far = (struct tm){.tm_year = 124, .tm_mon = (way == 2) == (z != 2 && z != 3) ? 0 : 6, .tm_mday = 10, .tm_isdst = -1};
          mktime(&far);
        }
        localtime_r(&t, &a);
        int was = a.tm_isdst;
        if (way < 2) mktime(&a);
        a.tm_isdst = -1;
        back = mktime(&a);
        printf(" %d%d%+lld", was, a.tm_isdst, (long long)(back - t));
      }
      printf("\n");
    }
  }
  return 0;
}
