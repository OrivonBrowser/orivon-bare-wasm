// The same jmp_buf in every build: what the jump needs, then the signal mask sigsetjmp saves.
#ifndef _SETJMP_H
#define _SETJMP_H

#ifdef __cplusplus
extern "C" {
#endif

#include <features.h>

#ifdef __wasm_exception_handling__
typedef int __jmp_buf[6];
#else
#include <wasi/api.h>
typedef __wasi_stack_snapshot_t __jmp_buf;
#endif

typedef struct __jmp_buf_tag {
  __jmp_buf __jb;
  unsigned long __fl;
  unsigned long __ss[128 / sizeof(long)];
} jmp_buf[1];

typedef jmp_buf sigjmp_buf;

// Never merged: of two calls in two branches made one, a jump to the first would go on with what the function's variables,
// which are no registers here that a jump puts back, held at the second.
#if __has_attribute(__nomerge__)
int setjmp(jmp_buf) __attribute__((__returns_twice__, __nomerge__));
#else
int setjmp(jmp_buf) __attribute__((__returns_twice__));
#endif
_Noreturn void longjmp(jmp_buf, int);
#define setjmp setjmp

#if defined(_POSIX_SOURCE) || defined(_POSIX_C_SOURCE) || defined(_XOPEN_SOURCE) || defined(_GNU_SOURCE) || defined(_BSD_SOURCE)
struct __jmp_buf_tag *__orivon_sigsave(sigjmp_buf, int);
// A macro: the jump comes back into the function that called setjmp, so setjmp has to be written there. The buffer is
// named once, as a program may make it in the argument (a push onto its own stack of buffers).
#define sigsetjmp(env, save) setjmp(__orivon_sigsave((env), (save)))
_Noreturn void siglongjmp(sigjmp_buf, int);
#endif

#if defined(_XOPEN_SOURCE) || defined(_GNU_SOURCE) || defined(_BSD_SOURCE)
#define _setjmp(env) setjmp(env)
#define _longjmp(env, val) longjmp((env), (val))
#endif

#ifdef __cplusplus
}
#endif

#endif
