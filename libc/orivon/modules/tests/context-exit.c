// A thread that runs on a context and leaves by jumps, as a runtime's thread does when it is asked to exit from a fiber:
// a jump inside the context, a switch back for good, a jump in the thread's own stack, then the thread's end.
// build: fork
#include <pthread.h>
#include <setjmp.h>
#include <stdio.h>
#include <ucontext.h>

static __thread ucontext_t back, work;
static __thread jmp_buf out, in;
static char stacks[4][65536];

static __attribute__((noinline)) void leave(jmp_buf to) { longjmp(to, 1); }

static void body(void)
{
	volatile int step = 0;
	if (!setjmp(in)) { step = 1; leave(in); }
	printf("in the context: %d\n", step);
	swapcontext(&work, &back);
}

static void *run(void *arg)
{
	if (setjmp(out)) return (void *)7;
	getcontext(&work);
	work.uc_stack.ss_sp = stacks[(long)arg];
	work.uc_stack.ss_size = sizeof stacks[0];
	work.uc_link = 0;
	makecontext(&work, body, 0);
	swapcontext(&back, &work);
	leave(out);
	return (void *)1;
}

static void exits(void) { pthread_exit((void *)8); }

static void *quit(void *arg)
{
	getcontext(&work);
	work.uc_stack.ss_sp = stacks[(long)arg];
	work.uc_stack.ss_size = sizeof stacks[0];
	work.uc_link = 0;
	makecontext(&work, exits, 0);
	swapcontext(&back, &work);
	return (void *)1;
}

int main(void)
{
	setvbuf(stdout, 0, _IONBF, 0);
	void *(*ways[])(void *) = { run, quit, run, quit };
	for (long i = 0; i < 4; i++) {
		pthread_t t;
		void *result;
		pthread_create(&t, 0, ways[i], (void *)i);
		pthread_join(t, &result);
		printf("thread %ld ended with %ld\n", i, (long)result);
	}
	return 0;
}
