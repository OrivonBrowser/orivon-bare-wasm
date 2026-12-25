// A program that asks the preprocessor whether it is on a Unix, after any header of the library, takes the Unix path.
#include <stdio.h>
int main (void)
{
#if defined(__unix__) && defined(__unix)
  puts("unix");
#else
  puts("not unix");
#endif
  return 0;
}
