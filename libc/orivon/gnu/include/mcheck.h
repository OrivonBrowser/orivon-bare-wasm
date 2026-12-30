/* glibc's checks of the heap, which it has kept in a library apart since 2.34: without that library the calls do nothing there either. */
#ifndef _MCHECK_H
#define _MCHECK_H 1
#include <features.h>
#ifdef __cplusplus
extern "C" {
#endif
enum mcheck_status { MCHECK_DISABLED = -1, MCHECK_OK, MCHECK_FREE, MCHECK_HEAD, MCHECK_TAIL };
int mcheck(void (*)(enum mcheck_status));
int mcheck_pedantic(void (*)(enum mcheck_status));
void mcheck_check_all(void);
enum mcheck_status mprobe(void *);
void mtrace(void);
void muntrace(void);
#ifdef __cplusplus
}
#endif
#endif
