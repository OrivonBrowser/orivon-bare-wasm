/* glibc's traps on floating point exceptions. WebAssembly has none, so asking for one fails, which a caller is to check;
 * asking for none, and what is enabled, answer that none is. In a file of their own: a program with its own keeps it. */
#include <fenv.h>

int feenableexcept(int excepts) { return excepts & FE_ALL_EXCEPT ? -1 : 0; }
int fedisableexcept(int excepts) { (void)excepts; return 0; }
int fegetexcept(void) { return 0; }
