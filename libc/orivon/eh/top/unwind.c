// pthread_exit and a cancelled thread run the destructors of the C++ objects on their stack, as with glibc: a thread's first function and
// main are called from a frame that catches, and the end of the thread is an exception thrown to it. A `catch (...)` on the way catches it
// too, and it goes on as that catch is left. What catches and throws is in the C++ library of the builds with exceptions (../catching.cpp, ../catching-fork.cpp);
// without it the two weak functions here leave a thread to end where it stands, as nothing on its stack has a destructor to run.
#include "orivon_any.h"
#include <stdint.h>
#include <stdlib.h>
#include "pthread_impl.h"
#include "orivon_unwind.h"

// A library that is started without a main has none.
__attribute__((__weak__)) int __main_void(void);

__attribute__((__weak__)) void *__orivon_catching(void *(*run)(void *), void *arg)
{
	return run(arg);
}

// Comes back where there is nothing to throw with.
__attribute__((__weak__)) void __orivon_throw(void *exception)
{
}

// The start of the _Unwind_Exception of <unwind.h>.
struct exception {
	_Alignas(16) uint64_t class;
	void (*cleanup)(int, struct exception *);
	uintptr_t private_1, private_2;
};

// What <pthread.h> makes of pthread_cleanup_push in C++, whose destructor runs the handler as the stack unwinds. In the thread's list its
// own part names no function.
struct __orivon_cleanup {
	struct __ptcb in_list;
	void (*run)(void *);
	void *arg;
	int wanted;
};

static _Thread_local struct exception the_end;
// Whether a frame that catches is below, which has not caught the end yet, and the handlers that are below it.
static _Thread_local int catches, ending;
static _Thread_local struct __ptcb *below;

static void run_handler(void (*handler)(void *), void *arg)
{
	ORIVON_CALL("vp", handler, ((long long[]){ORIVON_WORD(arg)}), arg);
}

// Handlers pushed by C, which has no destructors, run before the C++ frames under them unwind.
static void run_handlers(int all)
{
	pthread_t self = __pthread_self();
	struct __ptcb *top;
	while ((top = self->cancelbuf) && (all || (top != below && top->__f))) {
		self->cancelbuf = top->__next;
		if (top->__f) run_handler(top->__f, top->__x);
		else {
			struct __orivon_cleanup *own = (void *)top;
			if (own->wanted) run_handler(own->run, own->arg);
			own->wanted = 0;
		}
	}
}

void __orivon_cleanup_enter(struct __orivon_cleanup *own)
{
	own->in_list.__f = 0;
	__do_cleanup_push(&own->in_list);
}

void __orivon_cleanup_leave(struct __orivon_cleanup *own)
{
	__pthread_self()->cancelbuf = own->in_list.__next;
	if (own->wanted) run_handler(own->run, own->arg);
	if (ending) run_handlers(0);
}

// The runtime's list of the exceptions being handled.
struct cxa_globals {
	void *caught;
	unsigned int uncaught;
};
__attribute__((__weak__)) struct cxa_globals *__cxa_get_globals(void);

// Called as a catch (...) that did not throw the end on is left. glibc ends the program there; libc++'s own streams catch all that a read
// throws and keep it, so here the end goes on from where it was caught.
static void kept(int reason, struct exception *exception)
{
	if (__cxa_get_globals) __cxa_get_globals()->caught = 0;
	__orivon_throw(exception);
}

void *__orivon_until_end(void *(*run)(void *), void *arg)
{
	int catched = catches;
	struct __ptcb *was = below;
	catches = 1;
	ending = 0;
	below = __pthread_self()->cancelbuf;
	void *result = __orivon_catching(run, arg);
	catches = catched;
	below = was;
	return result;
}

void __orivon_unwind(void)
{
	if (!catches) return;
	ending = 1;
	run_handlers(0);
	// GNUCFOR and no language: only a catch of everything takes it.
	the_end = (struct exception){ .class = 0x474e5543464f5200, .cleanup = kept };
	__orivon_throw(&the_end);
}

// _Unwind_ForcedUnwind, for a program that ends its threads by one of its own. Its function is asked once, at the end of the stack: no frame
// can be shown to it before.
#define FORCED_TO_THE_END (2 | 8 | 16)
#define NOTHING_TO_UNWIND_WITH 5
typedef int stop_function(int, int, uint64_t, struct exception *, void *, void *);
static _Thread_local struct {
	struct exception *exception;
	stop_function *stop;
	void *arg;
} forced;

int _Unwind_ForcedUnwind(struct exception *exception, stop_function *stop, void *arg)
{
	forced.exception = exception;
	forced.stop = stop;
	forced.arg = arg;
	__orivon_throw(exception);
	forced.exception = 0;
	return NOTHING_TO_UNWIND_WITH;
}

void __orivon_end_caught(void *exception)
{
	if (exception == forced.exception) {
		catches = 0;
		forced.stop(1, FORCED_TO_THE_END, forced.exception->class, exception, 0, forced.arg);
		// It has nowhere to come back to.
		abort();
	}
	// Any other is the program's own, which nothing has caught.
	if (exception != &the_end) __orivon_throw(exception);
	catches = ending = 0;
	__orivon_thread_end();
}

void __orivon_all_handlers(void)
{
	catches = ending = 0;
	run_handlers(1);
}

static void *call_main(void *unused)
{
	return (void *)(intptr_t)__main_void();
}

// In place of the C start code's own, in a program that has threads.
int __orivon_main_until_end(void)
{
	return (int)(intptr_t)__orivon_until_end(call_main, 0);
}
