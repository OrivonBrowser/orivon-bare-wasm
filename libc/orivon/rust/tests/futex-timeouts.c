// What a futex wait answers when the word changes just before it sleeps, and with a time so far off that it is for ever: a
// lock's caller takes ETIMEDOUT for a wait that ended by itself, and Rust's Condvar and parking_lot say so to the program.
#define _GNU_SOURCE
#include <errno.h>
#include <limits.h>
#include <linux/futex.h>
#include <pthread.h>
#include <stdio.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

static int word, started;
static long futex(int *at, int op, int value, const struct timespec *time) {
	return syscall(SYS_futex, at, op | FUTEX_PRIVATE_FLAG, value, time, NULL, FUTEX_BITSET_MATCH_ANY);
}
static void *waker(void *arg) {
	long after = (long)arg;
	__atomic_store_n(&started, 1, __ATOMIC_SEQ_CST);
	if (after) usleep(after);
	__atomic_store_n(&word, 1, __ATOMIC_SEQ_CST);
	futex(&word, FUTEX_WAKE, 1, NULL);
	return NULL;
}
static void rounds(const char *name, int op, int count, long after, struct timespec time) {
	int ended = 0, timed = 0, other = 0;
	for (int i = 0; i < count; i++) {
		pthread_t thread;
		word = started = 0;
		pthread_create(&thread, NULL, waker, (void *)after);
		while (!__atomic_load_n(&started, __ATOMIC_SEQ_CST)) ;
		while (!__atomic_load_n(&word, __ATOMIC_SEQ_CST)) {
			long result = futex(&word, op, 0, &time);
			if (result == 0 || errno == EAGAIN) ended = 1;
			else if (errno == ETIMEDOUT) timed++;
			else if (errno != EINTR) other++;
		}
		pthread_join(thread, NULL);
	}
	printf("%s: ended by a wake %d, timed out %d, other %d\n", name, ended || !after, timed != 0, other != 0);
}
int main(void) {
	struct timespec now, soon;
	clock_gettime(CLOCK_MONOTONIC, &now);
	rounds("a minute", FUTEX_WAIT, 300, 0, (struct timespec){ 60, 0 });
	rounds("a minute, woken later", FUTEX_WAIT, 3, 20000, (struct timespec){ 60, 0 });
	rounds("until a minute from now", FUTEX_WAIT_BITSET, 300, 0, (struct timespec){ now.tv_sec + 60, 0 });
	rounds("the year 584 million", FUTEX_WAIT, 3, 20000, (struct timespec){ 18446744073709551LL, 0 });
	rounds("until then", FUTEX_WAIT_BITSET, 3, 20000, (struct timespec){ 18446744073709551LL, 615000000 });
	rounds("300 years", FUTEX_WAIT, 3, 20000, (struct timespec){ 9223372035LL, 0 });
	rounds("a month", FUTEX_WAIT, 3, 20000, (struct timespec){ 2592000, 0 });
	word = 0;
	soon = (struct timespec){ 0, 30000000 };
	long result = futex(&word, FUTEX_WAIT, 0, &soon);
	printf("30 ms and no wake: %ld, ETIMEDOUT %d\n", result, errno == ETIMEDOUT);
	result = futex(&word, FUTEX_WAIT, 1, &soon);
	printf("another value: %ld, EAGAIN %d\n", result, errno == EAGAIN);
	result = futex(&word, FUTEX_WAIT_BITSET, 0, &now);
	printf("a time gone by: %ld, ETIMEDOUT %d\n", result, errno == ETIMEDOUT);
}
