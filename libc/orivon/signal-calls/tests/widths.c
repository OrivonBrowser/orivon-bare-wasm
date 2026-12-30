// glibc takes a width, and a + sign, on any conversion of strftime(3).
// covers: f:strftime
#include <time.h>
#include "t.h"

int main(void) {
  time_t x = 981173106; struct tm a; gmtime_r(&x, &a);
  static const char *f[] = {"%_10A", "%010d", "%+4Y", "%+6Y", "%_6G", "%3y", "%12F", "% 4Y", "%+F", "%+C"};
  for (int i = 0; i < 10; i++) { char b[64] = ""; size_t n = strftime(b, sizeof b, f[i], &a); SAY("%s: %zu [%s]", f[i], n, b); }
  return 0;
}
