// linux: no, it counts what the library asks of the host in time
// build: eh
// env: LC_ALL=de_DE.UTF-8
// A language with no catalogue is looked for once: 20,000 messages after it take no more than a moment.
// covers: f:gettext f:bindtextdomain
#include <libintl.h>
#include <locale.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

int main(void) {
  setlocale(LC_ALL, "");
  bindtextdomain("none", "/nowhere/locale");
  textdomain("none");
  struct timespec a, b;
  clock_gettime(CLOCK_MONOTONIC, &a);
  int same = 0;
  for (int i = 0; i < 20000; i++) same += !strcmp(gettext("Hello"), "Hello");
  clock_gettime(CLOCK_MONOTONIC, &b);
  printf("%d %s\n", same, b.tv_sec - a.tv_sec > 2 ? "slow" : "quick");
}
