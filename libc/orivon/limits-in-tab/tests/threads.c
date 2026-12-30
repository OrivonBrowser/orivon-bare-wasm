// As many threads as there may be, all waiting for one condition: the next pthread_create fails with EAGAIN, and all of them join.
// limit: 240
// covers: f:pthread_create f:pthread_cond_broadcast f:pthread_join
#include <errno.h>
#include <limits.h>
#include <pthread.h>
#include <stdio.h>

#define MOST 1500
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t all_there = PTHREAD_COND_INITIALIZER, go = PTHREAD_COND_INITIALIZER;
static int there, open_now, passed;

static void *wait_for_all(void *arg)
{
	pthread_mutex_lock(&lock);
	there++;
	pthread_cond_signal(&all_there);
	while (!open_now) pthread_cond_wait(&go, &lock);
	passed++;
	pthread_mutex_unlock(&lock);
	return arg;
}

int main(void)
{
	static pthread_t threads[MOST];
	pthread_attr_t small;
	pthread_attr_init(&small);
	pthread_attr_setstacksize(&small, PTHREAD_STACK_MIN);
	setvbuf(stdout, 0, _IONBF, 0);
	for (int round = 1; round <= 4; round++) {
		int made = 0, error = 0, right = 1;
		there = open_now = passed = 0;
		while (made < MOST && !(error = pthread_create(&threads[made], &small, wait_for_all, &threads[made]))) made++;
		if (made < 100 || (error && error != EAGAIN)) right = 0;
		pthread_mutex_lock(&lock);
		while (there < made) pthread_cond_wait(&all_there, &lock);
		open_now = 1;
		pthread_cond_broadcast(&go);
		pthread_mutex_unlock(&lock);
		for (int i = 0; i < made; i++) {
			void *answer = 0;
			if (pthread_join(threads[i], &answer) || answer != &threads[i]) right = 0;
		}
		printf("round %d: %s\n", round, right && passed == made ? "each thread was made and joined, or refused" : "wrong");
	}
	return 0;
}
