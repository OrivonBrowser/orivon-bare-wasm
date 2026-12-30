// A zone named by TZ, read from the computer's zone files (tzset(3)): a name such as Europe/Rome, and a missing one.
// covers: f:tzset f:localtime f:localtime_r f:mktime f:ctime f:ctime_r
#include <time.h>
#include <sys/stat.h>
#include "t.h"

int main(void) {
  struct stat st; SAY("zone files %d", stat("/usr/share/zoneinfo/Europe/Rome", &st) == 0);
  static const char *z[] = {"Europe/Rome", ":Europe/Rome", "America/New_York", "Asia/Kolkata", "Australia/Lord_Howe", "UTC", "Etc/GMT-14", "No/Such_Zone", "/usr/share/zoneinfo/Asia/Tokyo"};
  static const time_t at[] = {-2000000000, 0, 700000000, 1721000000, 1735000000, 4000000000LL};
  for (int i = 0; i < 9; i++) {
    setenv("TZ", z[i], 1); tzset();
    if (i < 3) SAY("%s: %s %s %ld %d", z[i], tzname[0], tzname[1], timezone, !!daylight); else if (i != 7) SAY("%s: %s %ld", z[i], tzname[0], timezone); else SAY("%s: %ld", z[i], timezone);
    for (int k = 0; k < 6; k++) { struct tm a; char b[64], c[64]; localtime_r(&at[k], &a); strftime(b, sizeof b, i != 7 ? "%F %T %z %Z" : "%F %T %z", &a); time_t back = mktime(&a); ctime_r(&at[k], c); c[strlen(c) - 1] = 0; struct tm *p = localtime(&at[k]); SAY("  %s dst %d back %d ctime %s %s same %d", b, a.tm_isdst, back == at[k], c, ctime(&at[k])[0] ? "-" : "?", p->tm_hour == a.tm_hour); }
  }
  return 0;
}
