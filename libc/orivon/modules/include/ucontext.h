#ifndef _UCONTEXT_H
#define _UCONTEXT_H

#ifdef __cplusplus
extern "C" {
#endif

#include <features.h>
#include <setjmp.h>
#include <signal.h>
#include <bits/gnu/signal-posix.h>

int getcontext(ucontext_t *);
int setcontext(const ucontext_t *);
int swapcontext(ucontext_t *__restrict, const ucontext_t *__restrict);
void makecontext(ucontext_t *, void (*)(), int, ...);

void __orivon_getcontext(ucontext_t *);
static __inline__ int __orivon_context_taken(int unused) { (void)unused; return 0; }
// A macro: a later setcontext comes back into the function that asked, so the point has to be taken there. It expands to
// a call of one name, so that C++ may write ::getcontext(ucp), as Boost.Context does.
#define getcontext(ucp) __orivon_context_taken((__orivon_getcontext(ucp), setjmp(*(jmp_buf *)(ucp)->__jb)))

// The same for swapcontext, whose place a later jump within one stack comes back to. Each argument is evaluated once.
int __orivon_context_leave(ucontext_t *__restrict, const ucontext_t *__restrict);
void *__orivon_context_place(void);
int __orivon_context_swap(int);
#define swapcontext(from, to) \
  __orivon_context_swap(__orivon_context_leave(from, to) && setjmp(*(jmp_buf *)__orivon_context_place()))

#ifdef __cplusplus
}
#endif

#endif
