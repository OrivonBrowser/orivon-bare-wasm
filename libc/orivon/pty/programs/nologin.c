/* Until the library has them: as for a program with no login, which is what nano and glob allow for. */
#include <errno.h>
#include <stddef.h>
char *getlogin(void) { errno = ENXIO; return NULL; }
int getlogin_r(char *name, size_t size) { return ENXIO; }
