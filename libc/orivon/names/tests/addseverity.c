// addseverity gives fmtmsg classes of its own.
// covers: f:fmtmsg
#define _GNU_SOURCE
#include <fmtmsg.h>
#include <stdio.h>
#include <unistd.h>

int main(void) {
  setvbuf(stdout, 0, _IOLBF, 0);
  dup2(1, 2);
  printf("add 9: %d\n", addseverity(9, "NOTE"));
  printf("fmtmsg: %d\n", fmtmsg(MM_PRINT, "a:b", 9, "text", 0, 0));
  fmtmsg(MM_PRINT, "a:b", MM_WARNING, "text", "mend it", "a:b:1");
  printf("console: %d\n", fmtmsg(MM_CONSOLE, "a:b", 9, "text", 0, 0));
  printf("change 9: %d\n", addseverity(9, "OTHER"));
  fmtmsg(MM_PRINT, "a:b", 9, "text", 0, 0);
  printf("add a reserved one: %d\n", addseverity(MM_ERROR, "NOTE"));
  printf("add a negative one: %d\n", addseverity(-1, "NOTE"));
  printf("remove 9: %d\n", addseverity(9, 0));
  printf("remove it again: %d\n", addseverity(9, 0));
  printf("fmtmsg after: %d\n", fmtmsg(MM_PRINT, "a:b", 9, "text", 0, 0));
  return 0;
}
