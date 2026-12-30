// Many stacks of the program's own, as a runtime with fibers makes them: a pool of mappings with a guard page each, a
// context per piece of work that is left for good once it is done, and several threads at once.
// limit: 90
// covers: f:mprotect
#include <pthread.h>
#include <stdio.h>
#include <sys/mman.h>
#include <ucontext.h>
#include <unistd.h>

#define SIZE (64 * 1024)
#define EACH 1000
#define THREADS 60

static __thread ucontext_t back, work;
static __thread int done, own;
static __thread const char *low;

static void body(void)
{
	volatile char used[4096];
	used[0] = used[4095] = 1;
	if ((const char *)used >= low && (const char *)used < low + SIZE) own++;
	done++;
	swapcontext(&work, &back);
}

static void *run(void *arg)
{
	long page = sysconf(_SC_PAGESIZE);
	char *map = mmap(0, SIZE + page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (map == MAP_FAILED || mprotect(map, page, PROT_NONE)) return 0;
	for (int i = 0; i < EACH; i++) {
		if (getcontext(&work)) return 0;
		low = map + page;
		work.uc_stack.ss_sp = map + page;
		work.uc_stack.ss_size = SIZE;
		work.uc_link = 0;
		makecontext(&work, body, 0);
		if (swapcontext(&back, &work)) return 0;
	}
	*(int *)arg = own == done ? done : -done;
	munmap(map, SIZE + page);
	return 0;
}

int main(void)
{
	pthread_t threads[THREADS];
	int results[THREADS] = {0};
	for (int i = 0; i < THREADS; i++) pthread_create(&threads[i], 0, run, &results[i]);
	int total = 0;
	for (int i = 0; i < THREADS; i++) { pthread_join(threads[i], 0); total += results[i]; }
	printf("%d of %d contexts ran, each on its own stack\n", total, THREADS * EACH);
	return 0;
}
