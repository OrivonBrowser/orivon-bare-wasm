// Contexts past what a tab can hold: each is made or refused with ENOMEM, and those that were made all run to their end.
// limit: 400
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <ucontext.h>
#include <unistd.h>

#define SIZE 16384
static __thread ucontext_t home, *all;
static __thread int current, reached, ended;

static void body(void)
{
	int me = current;
	reached++;
	swapcontext(&all[me], &home);
	ended++;
}

// Makes up to `count` that wait at once, then lets each go on to its end. Answers how many there were, or -1 for a wrong answer.
static int round_of(int count)
{
	char *stacks = malloc((size_t)count * SIZE);
	all = calloc(count, sizeof *all);
	if (!stacks || !all) { free(stacks); free(all); return 0; } // Refused too: the memory for so many stacks.
	reached = ended = 0;
	int made = 0, wrong = 0;
	for (; made < count; made++) {
		getcontext(&all[made]);
		all[made].uc_stack.ss_sp = stacks + (size_t)made * SIZE;
		all[made].uc_stack.ss_size = SIZE;
		all[made].uc_link = &home;
		makecontext(&all[made], body, 0);
		current = made;
		if (swapcontext(&home, &all[made])) { wrong = errno != ENOMEM; break; }
	}
	for (int i = 0; i < made; i++) if (swapcontext(&home, &all[i])) wrong = 1;
	if (reached != made || ended != made) wrong = 1;
	free(stacks);
	free(all);
	return wrong ? -1 : made;
}

static void *some(void *arg) { *(int *)arg = round_of(1000); return 0; }

int main(void)
{
	setvbuf(stdout, 0, _IOLBF, 0);
	int made = round_of(30000);
	printf("30000 at once: %s\n", made >= 2000 ? "each ran or was refused" : "wrong");
	int whole = 0;
	for (int i = 0; i < 130; i++) whole += round_of(1000) == 1000;
	printf("%d of 130 rounds of 1000\n", whole);
	int again = 0;
	for (int i = 0; i < 100000; i++) again += round_of(1) == 1;
	printf("%d one after another\n", again);
	pthread_t threads[60];
	int results[60], right = 0;
	for (int i = 0; i < 60; i++) {
		results[i] = -1;
		for (int tries = 0; pthread_create(&threads[i], 0, some, &results[i]) && tries < 1000; tries++) usleep(10000);
	}
	for (int i = 0; i < 60; i++) pthread_join(threads[i], 0), right += results[i] >= 0;
	printf("%d of 60 threads with 1000 each: each ran or was refused\n", right);
	printf("and then 1000: %s\n", round_of(1000) == 1000 ? "yes" : "no");
	return 0;
}
