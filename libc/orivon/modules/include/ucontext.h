#ifndef _UCONTEXT_H
#define _UCONTEXT_H

#ifdef __cplusplus
extern "C" {
#endif

#include <features.h>
#include <setjmp.h>
#include <signal.h>

int getcontext(ucontext_t *);
int setcontext(const ucontext_t *);
int swapcontext(ucontext_t *__restrict, const ucontext_t *__restrict);
void makecontext(ucontext_t *, void (*)(), int, ...);

void __orivon_getcontext(ucontext_t *);
static __inline__ int __orivon_context_taken(int unused) { (void)unused; return 0; }
// A macro: a later setcontext comes back into the function that asked, so the point has to be taken there. It expands to
// a call of one name, so that C++ may write ::getcontext(ucp), as Boost.Context does.
#define getcontext(ucp) __orivon_context_taken((__orivon_getcontext(ucp), setjmp(*(jmp_buf *)(ucp)->__jb)))

#ifdef __cplusplus
}
#endif

#endif
