// getcontext, setcontext, makecontext and swapcontext over WASIX's contexts. A context that was switched away from waits
// inside the switch; one taken by getcontext is a jump buffer, valid in the WASIX context it was taken in.
#define _GNU_SOURCE
#include "orivon_any.h"
#include <errno.h>
#include <setjmp.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <ucontext.h>
#include <wasi/api.h>

_Static_assert(sizeof(jmp_buf) <= sizeof((ucontext_t){0}.__jb), "a jump buffer fits the context");

enum { TAKEN = 1, LEFT, MADE };

// The WASIX context that runs, 0 for the one the thread began with.
static _Thread_local __wasi_context_id_t running;
// A context whose function has returned, freed by whoever runs next; and what a woken context still has to do.
static _Thread_local __wasi_context_id_t finished;
static _Thread_local const ucontext_t *jumping;
static _Thread_local ucontext_t *starting;

// Tells the host of a stack of the program's own: the context starts on it, and takes none of the host's.
__attribute__((import_module("orivon_32v1"), import_name("context_own_stack")))
void __orivon_context_own_stack(__wasi_context_id_t id, void *low, void *high);

static int failed(int error) {
  errno = error;
  return -1;
}

static void restore(const ucontext_t *context) { pthread_sigmask(SIG_SETMASK, &context->uc_sigmask, 0); }

void __orivon_getcontext(ucontext_t *context) {
  context->__kind = TAKEN;
  context->__context = running;
  pthread_sigmask(SIG_SETMASK, 0, &context->uc_sigmask);
}

// What getcontext answers where its name is taken as a function's address, which has no frame to come back to.
int (getcontext)(ucontext_t *context) { return failed(ENOSYS); }

// What has to be done on being woken.
static void woken(void) {
  if (finished) {
    if (__wasi_context_destroy(finished)) {} // Gone either way.
    finished = 0;
  }
  const ucontext_t *target = jumping;
  if (target) {
    jumping = 0;
    restore(target);
    longjmp(*(jmp_buf *)((ucontext_t *)target)->__jb, 1);
  }
}

static int enter(__wasi_context_id_t next) {
  __wasi_context_id_t from = running;
  running = next;
  if (__wasi_context_switch(next)) {
    running = from;
    return failed(EINVAL);
  }
  woken();
  return 0;
}

__attribute__((noinline, noreturn)) static void run(ucontext_t *context) {
  woken();
  restore(context);
  void (*function)() = context->__function;
  long *a = context->__args;
  // Called through the type makecontext was given arguments for, or by what the function declares.
  char type[] = "viiiiiiii";
  type[1 + context->__argc] = 0;
  if (__orivon_is(ORIVON_ANY(function), type)) {
    switch (context->__argc) {
      case 0: ((void (*)(void))function)(); break;
      case 1: ((void (*)(long))function)(a[0]); break;
      case 2: ((void (*)(long, long))function)(a[0], a[1]); break;
      case 3: ((void (*)(long, long, long))function)(a[0], a[1], a[2]); break;
      case 4: ((void (*)(long, long, long, long))function)(a[0], a[1], a[2], a[3]); break;
      case 5: ((void (*)(long, long, long, long, long))function)(a[0], a[1], a[2], a[3], a[4]); break;
      case 6: ((void (*)(long, long, long, long, long, long))function)(a[0], a[1], a[2], a[3], a[4], a[5]); break;
      case 7: ((void (*)(long, long, long, long, long, long, long))function)(a[0], a[1], a[2], a[3], a[4], a[5], a[6]); break;
      default: ((void (*)(long, long, long, long, long, long, long, long))function)(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7]); break;
    }
  } else {
    long long words[8];
    for (int i = 0; i < context->__argc; i++) words[i] = a[i];
    __orivon_call_as(ORIVON_ANY(function), type, words);
  }
  // The function returned: the context goes on in uc_link, and without one the program ends, as with glibc.
  if (context->uc_link) {
    finished = running;
    setcontext(context->uc_link);
  }
  exit(0);
}

// A WASIX context begins with no arguments. The host has set the stack pointer to the top of the caller's stack.
static void begin(void) { run(starting); }

// Leaves the running context for `target`: the caller's own jump buffer and mask are dealt with before.
static int resume(const ucontext_t *target) {
  if (target->__kind == MADE) {
    __wasi_context_id_t next;
    int error = __wasi_context_create(&next, (__wasi_function_pointer_t)begin);
    if (error) return failed(error);
    if (target->uc_stack.ss_sp && target->uc_stack.ss_size)
      __orivon_context_own_stack(next, target->uc_stack.ss_sp, (char *)target->uc_stack.ss_sp + target->uc_stack.ss_size);
    starting = (ucontext_t *)target;
    return enter(next);
  }
  if (target->__kind == TAKEN) {
    jumping = target;
    if (target->__context == running) {
      woken();
    }
    return enter(target->__context);
  }
  if (target->__kind == LEFT) {
    restore(target);
    return target->__context == running ? 0 : enter(target->__context);
  }
  return failed(EINVAL);
}

int setcontext(const ucontext_t *context) { return resume(context); }

int swapcontext(ucontext_t *restrict from, const ucontext_t *restrict to) {
  from->__kind = LEFT;
  from->__context = running;
  pthread_sigmask(SIG_SETMASK, 0, &from->uc_sigmask);
  return resume(to);
}

void makecontext(ucontext_t *context, void (*function)(), int argc, ...) {
  va_list arguments;
  va_start(arguments, argc);
  context->__kind = MADE;
  context->__function = function;
  context->__argc = argc < 0 ? 0 : argc > 8 ? 8 : argc;
  for (int i = 0; i < context->__argc; i++) context->__args[i] = va_arg(arguments, long);
  va_end(arguments);
}
