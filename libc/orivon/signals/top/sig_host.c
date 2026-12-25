/* What the library and the host say to each other about signals. */
#include "orivon_any.h"
#include <signal.h>
#include <errno.h>
#include <string.h>
#include "syscall.h"
#include "pthread_impl.h"
#include "orivon_signals.h"

weak int __orivon_cancel_due(void) { return 0; }
weak void __orivon_cancel_signal(void) {}

__thread unsigned __sig_tells;

void __sig_tell_mask(const sigset_t *mask)
{
	__sig_tells++;
	__syscall(SYS_rt_sigprocmask, SIG_SETMASK, mask, 0, _NSIG/8);
}

void __sig_tell_child(int ignored, unsigned long flags)
{
	__syscall(SYS_rt_sigaction, SIGCHLD, ignored, flags & SA_NOCLDWAIT, _NSIG/8);
}

void __sig_start_mask(void)
{
	sigset_t mask;
	memset(&mask, 0, sizeof mask);
	if (__syscall(SYS_rt_sigprocmask, SIG_BLOCK, 0, &mask, _NSIG/8) == 0)
		__pthread_self()->sigmask = mask;
}

/* A set size of 0 asks for what came with the signal being delivered, and waits for none. */
int __sig_take_info(int sig, siginfo_t *si)
{
	unsigned long set[_NSIG/8/sizeof(long)] = {0};
	set[(sig-1)/(8*sizeof(long))] |= 1UL << (sig-1)%(8*sizeof(long));
	long r = __syscall(SYS_rt_sigtimedwait, set, si, 0, 0);
	return r < 0 ? -1 : (int)r;
}

/* A handler with SA_ONSTACK runs on the alternate stack: the C stack pointer is moved there. */
__asm__(
	".text\n"
	".globaltype __stack_pointer, i32\n"
	".globl __sig_call_on\n"
	".type __sig_call_on,@function\n"
	"__sig_call_on:\n"
	".functype __sig_call_on (i32, i32, i32) -> ()\n"
	".local i32\n"
	"global.get __stack_pointer\n"
	"local.set 3\n"
	"local.get 0\n"
	"global.set __stack_pointer\n"
	"local.get 2\n"
	"local.get 1\n"
	"call_indirect (i32) -> ()\n"
	"local.get 3\n"
	"global.set __stack_pointer\n"
	"end_function\n"
);
void __sig_call_on(void *top, void (*)(void *), void *);

typedef void with_info_t(int, siginfo_t *, void *);

/* Told by the address, as on Linux: a handler may leave by siglongjmp and never come back. */
int __sig_on_altstack(void)
{
	char *here = (char *)__builtin_frame_address(0), *base = __sig_altstack.ss_sp;
	return !(__sig_altstack.ss_flags & SS_DISABLE) && here > base && here <= base + __sig_altstack.ss_size;
}

struct delivery {
	void (*handler)(int);
	int with_info, sig;
	siginfo_t *si;
	sigset_t *resume;
};

/* Calls the handler by what it declares: old C writes void f(), int f(int), or one kind where the other is asked. */
static void deliver(void *p)
{
	const struct delivery *d = p;
	long long words[3] = {d->sig, ORIVON_WORD(d->si), 0};
	union { void (*plain)(int); with_info_t *info; } as = { .plain = d->handler };
	if (!d->with_info) {
		ORIVON_CALL("vi", as.plain, words, d->sig);
		return;
	}
	/* There are no registers to show. The mask to go back to is the handler's to change, as on Linux. */
	ucontext_t context = { .uc_stack = __sig_altstack, .uc_sigmask = *d->resume };
	words[2] = ORIVON_WORD(&context);
	ORIVON_CALL("vipp", as.info, words, d->sig, d->si, &context);
	*d->resume = context.uc_sigmask;
}

/* Where the stack that was left for the alternate one stopped: what lies below is free while a handler runs on the
 * alternate stack, and is where the host writes the frames of a jump or a fork made from it. */
static __thread uintptr_t left_at;

__attribute__((export_name("__orivon_left_stack")))
uintptr_t __orivon_left_stack(void)
{
	return __sig_on_altstack() ? left_at : 0;
}

void __sig_run_handler(void (*handler)(int), int with_info, int on_stack, int sig, siginfo_t *si, sigset_t *resume)
{
	stack_t alt = __sig_altstack;
	struct delivery d = {handler, with_info, sig, si, resume};
	if (on_stack && !(alt.ss_flags & SS_DISABLE) && !__sig_on_altstack()) {
		void *top = (void *)(((uintptr_t)alt.ss_sp + alt.ss_size) & ~(uintptr_t)15);
		left_at = (uintptr_t)__builtin_frame_address(0) & ~(uintptr_t)15;
		__sig_call_on(top, deliver, &d);
	} else {
		deliver(&d);
	}
}
