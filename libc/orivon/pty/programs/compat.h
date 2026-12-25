/* For the builds with fork() until <setjmp.h> declares these there: the signal mask is not saved. */
#include <setjmp.h>
#define sigsetjmp(env, save) setjmp(env)
#define siglongjmp(env, value) longjmp(env, value)
#include <errno.h>
/* bash defines its own mkfifo over mknod, which the library does not have. */
static __inline__ __attribute__((unused)) int mknod(const char *path, unsigned mode, unsigned long long device) { errno = ENOSYS; return -1; }
