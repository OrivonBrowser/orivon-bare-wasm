// Local time: UTC when the program is told nothing, and what TZ says when it is told.
// covers: b:64
// linux: no, this computer knows its time zone: the output is written by hand from the table's sentence and tzset(3)
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/time.h>
static void show(const char *w, time_t t) { struct tm l; localtime_r(&t, &l); char s[96]; strftime(s, sizeof s, "%F %T %Z %z", &l); printf("%s: %s dst %d off %ld timezone %ld %s/%s day %d\n", w, s, l.tm_isdst, l.tm_gmtoff, timezone, tzname[0], daylight ? tzname[1] : "-", !!daylight); }
int main(void) {
  time_t a = 1700000000, b = 1720000000; unsetenv("TZ"); tzset(); show("winter", a); show("summer", b);
  { struct tm l, g; localtime_r(&a, &l); gmtime_r(&a, &g); printf("same %d %d\n", l.tm_hour == g.tm_hour && l.tm_min == g.tm_min && l.tm_mday == g.tm_mday, mktime(&l) == a); }
  { char s[32]; printf("ctime %s", ctime_r(&a, s)); }
  { time_t now = time(0); struct tm l; localtime_r(&now, &l); printf("now %d\n", l.tm_year >= 126 && l.tm_gmtoff == 0); }
  setenv("TZ", "UTC0", 1); tzset(); show("UTC0", a);
  setenv("TZ", "EST5EDT,M3.2.0,M11.1.0", 1); tzset(); show("rule winter", a); show("rule summer", b);
  setenv("TZ", "<+0530>-5:30", 1); tzset(); show("half", a);
  setenv("TZ", "JST-9", 1); tzset(); show("jst", a); { struct tm l; localtime_r(&a, &l); printf("back %d\n", mktime(&l) == a); }
  setenv("TZ", "", 1); tzset(); show("empty", a);
  return 0;
}
