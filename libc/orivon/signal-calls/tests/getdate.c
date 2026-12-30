// getdate(3): a date read by the templates of the file DATEMSK names.
// covers: f:getdate
#include <time.h>
#include "t.h"

static void try(const char *s) {
  getdate_err = 0; struct tm *t = getdate(s);
  /* a field the template does not give is taken from now, so the time is printed only where one was read */
  if (t && strchr(s, ':')) SAY("'%s': %d-%d-%d %d:%d:%d w %d", s, t->tm_year, t->tm_mon, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec, t->tm_wday);
  else if (t) SAY("'%s': %d-%d-%d w %d", s, t->tm_year, t->tm_mon, t->tm_mday, t->tm_wday);
  else SAY("'%s': error %d", s, getdate_err);
}

int main(void) {
  setenv("TZ", "UTC0", 1); tzset();
  unsetenv("DATEMSK"); try("x");
  setenv("DATEMSK", "", 1); try("x");
  setenv("DATEMSK", "no-such-file", 1); try("x");
  setenv("DATEMSK", ".", 1); try("x");
  FILE *f = fopen("mask.tmp", "w"); fputs("%Y-%m-%d\n%d/%m/%Y %H:%M\n%B %d %Y\n%Y %j\n", f); fclose(f);
  setenv("DATEMSK", "mask.tmp", 1);
  try("2024-03-05"); try("5/3/2024 14:30"); try("march 5 2024"); try("  2024-03-05  "); try("2024 100"); try("nothing like it"); try("2024-02-30"); try("2024-03-05 extra");
  unlink("mask.tmp");
  return 0;
}
