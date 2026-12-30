// ecvt, fcvt and gcvt: digits, decimal point and sign. Past 15 digits, and left of the point, glibc scales by steps of ten and its last digits are off;
// here they are rounded right. So of those the first 15 digits and the length are compared, and 1e15, which it takes for a little less, is left out.
// covers: f:ecvt f:fcvt f:gcvt
#define _DEFAULT_SOURCE
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(void) {
  const double v[] = { 0, -0.0, 1, -1, 0.5, 1.5, 2.5, 123.456, -123.456, 0.000123456, 1.25e-20, 1e20, 9.999999, 99999.5, 3.141592653589793, 1e15, 0.1, 100, INFINITY, -INFINITY, NAN, 4.9e-324, 1.7976931348623157e308, 0.05, 0.0004 };
  const int nd[] = { -1, 0, 1, 2, 3, 6, 10, 15, 17, 30 };
  char buf[512];
  for (unsigned i = 0; i < sizeof v / sizeof *v; i++)
    for (unsigned j = 0; j < sizeof nd / sizeof *nd; j++) {
      int dp = 99, sg = 99; char *p = ecvt(v[i], nd[j], &dp, &sg);
      printf("%u/%d e \"%.15s\" %d %d %d", i, nd[j], p, (int)strlen(p), dp, sg);
      p = fcvt(v[i], nd[j], &dp, &sg); printf(" f \"%.*s\" %d %d %d", nd[j] < 0 ? 15 : 40, p, (int)strlen(p), dp, sg);
      if (nd[j] >= 0) printf(" g \"%s\" %d", gcvt(v[i], nd[j], buf), gcvt(v[i], nd[j], buf) == buf);
      putchar('\n');
    }
  return 0;
}
